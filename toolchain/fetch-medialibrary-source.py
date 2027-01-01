#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reconstituer les seules sources natives VideoLAN verrouillées, sans médias."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import tempfile
from urllib.parse import quote
from urllib.request import build_opener, HTTPRedirectHandler, Request

LOCK = Path(__file__).with_name("medialibrary-source.lock.json")
REPOS = {
    "medialibrary": ("8d573499ae79298f772e23bfc46dabf486843c25", "",
        {".gitmodules", "COPYING", "README.md", "config.h.in", "medialibrary.pc.in",
         "meson.build", "meson_options.txt"}),
    "libvlcpp": ("44c1f48e56a66c3f418175af1e1ef3fd1ab1b118", "libvlcpp/",
        {"AUTHORS", "COPYING", "README.md"}),
}


def inventory(lock):
    if set(lock) != set(REPOS):
        raise ValueError("Dépôts VideoLAN différents")
    result = {}
    for repo, (commit, prefix, top) in REPOS.items():
        spec = lock[repo]
        if spec["commit"] != commit or not top <= spec["files"].keys():
            raise ValueError("Référence ou documents de source différents")
        for name, record in spec["files"].items():
            path = PurePosixPath(name)
            if (path.as_posix() != name or path.is_absolute() or ".." in path.parts
                    or not re.fullmatch(r"[A-Za-z0-9_./+-]+", name)):
                raise ValueError(f"Chemin source interdit : {name}")
            allowed = (name in top or
                       (repo == "medialibrary" and path.parts[0] in ("src", "include")
                        and path.suffix in (".h", ".hpp", ".cpp", ".c", ".mm", ".sql", ".build", ".in", ".txt"))
                       or (repo == "libvlcpp" and path.parts[0] == "vlcpp" and path.suffix in (".h", ".hpp")))
            if (not allowed or not re.fullmatch(r"[0-9a-f]{40}", record["git_blob"])
                    or not re.fullmatch(r"[0-9a-f]{64}", record["sha256"])
                    or type(record["size"]) is not int or not 0 < record["size"] <= 1024*1024):
                raise ValueError(f"Source interdite ou non attestée : {name}")
            full = prefix + name
            if full in result:
                raise ValueError("Source dupliquée")
            result[full] = (repo, commit, name, record)
    if sum(entry[3]["size"] for entry in result.values()) > 16*1024*1024:
        raise ValueError("Budget de sources dépassé")
    return result


def verified_bytes(name, data, record):
    if (len(data) != record["size"] or b"\0" in data
            or hashlib.sha256(data).hexdigest() != record["sha256"]
            or hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest() != record["git_blob"]):
        raise ValueError(f"Blob VideoLAN différent : {name}")


def inspect(directory, lock):
    files = inventory(lock)
    if not directory.is_dir() or directory.resolve() != directory:
        raise ValueError("Répertoire de sources absent ou redirigé")
    actual = set()
    for path in directory.rglob("*"):
        if path.is_symlink() or not (path.is_dir() or path.is_file()):
            raise ValueError("Entrée de source non régulière")
        if not path.is_file():
            continue
        name = path.relative_to(directory).as_posix()
        if name == "source-inventory.json":
            if json.loads(path.read_text()) != lock:
                raise ValueError("Inventaire local différent")
            continue
        if name not in files:
            raise ValueError(f"Source non attestée : {name}")
        record = files[name][3]
        if path.stat().st_size != record["size"]:
            raise ValueError(f"Taille source différente : {name}")
        verified_bytes(name, path.read_bytes(), record)
        actual.add(name)
    return actual


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise ValueError("Redirection de source interdite")


def fetch(entry):
    repo, commit, name, record = entry
    url = f"https://code.videolan.org/videolan/{repo}/-/raw/{commit}/{quote(name, safe='/')}"
    with build_opener(NoRedirect()).open(Request(url, headers={"Accept-Encoding": "identity",
                                  "User-Agent": "PS4-Kit source"}), timeout=30) as response:
        if response.status != 200 or response.geturl() != url:
            raise ValueError(f"Réponse source inattendue : {name}")
        data = response.read(record["size"]+1)
    verified_bytes(name, data, record)
    return data


def acquire(directory, lock, *, download=False, downloader=fetch):
    files = inventory(lock)
    directory = directory.absolute()
    parent = directory.parent
    if not parent.is_dir() or parent.resolve()!=parent or directory.resolve()!=directory:
        raise ValueError("Destination non canonique")
    if any((path/"sdk-manifest.json").exists() for path in (parent,*parent.parents)):
        raise ValueError("Ne pas installer les sources dans le SDK")
    present = directory.exists()
    previous = inspect(directory,lock) if present else set()
    missing = files.keys()-previous
    if missing and not download:
        raise ValueError("Sources absentes ou incomplètes ; utiliser --download explicitement")
    if missing:
        with tempfile.TemporaryDirectory(prefix=".medialibrary-source-",dir=parent) as tmp:
            stage=Path(tmp)/"source"
            stage.mkdir()
            def get(name):
                data=downloader(files[name])
                verified_bytes(name,data,files[name][3])
                path=stage/name
                path.parent.mkdir(parents=True,exist_ok=True)
                with path.open("xb") as f:
                    f.write(data)
            with ThreadPoolExecutor(max_workers=8) as pool:
                list(pool.map(get,sorted(missing)))
            if inspect(stage,lock)!=missing:
                raise ValueError("Récupération de sources incomplète")
            if present:
                if inspect(directory,lock)!=previous:
                    raise ValueError("Sources modifiées pendant l'acquisition")
                for name in sorted(missing):
                    path=directory/name
                    path.parent.mkdir(parents=True,exist_ok=True)
                    if path.parent.resolve()!=path.parent:
                        raise ValueError("Chemin de source redirigé")
                    os.link(stage/name,path,follow_symlinks=False)
            else:
                if directory.exists() or directory.is_symlink():
                    raise ValueError("Destination créée pendant l'acquisition")
                stage.rename(directory)
    if inspect(directory,lock)!=files.keys():
        raise ValueError("Inventaire exact de sources incomplet")
    return hashlib.sha256("".join(
        files[name][3]["sha256"]+"  "+name+"\n" for name in sorted(files)).encode()).hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory",type=Path,required=True)
    parser.add_argument("--download",action="store_true")
    args=parser.parse_args()
    try:
        lock=json.loads(LOCK.read_text())
        files=inventory(lock)
        directory=args.directory.absolute()
        if args.download and (not directory.exists() or inspect(directory,lock)!=files.keys()):
            guard=runpy.run_path(str(LOCK.parents[1]/"scripts/disk_guard.py"))
            guard["admit_build"](directory.parent,32*1024*1024)
        identity=acquire(directory,lock,download=args.download)
        print(f"{len(files)} sources, {sum(x[3]['size'] for x in files.values())} octets ; SHA-256 inventaire {identity}")
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"Sources MediaLibrary refusées : {error}\n")


if __name__=="__main__":
    main()
