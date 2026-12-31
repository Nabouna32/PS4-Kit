#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reconstituer uniquement les sources SDL2 Orbis attestées, sans les médias amont."""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import tempfile
import time
from urllib.error import URLError
from urllib.parse import quote
from urllib.request import build_opener, HTTPRedirectHandler, Request

LOCK = Path(__file__).with_name("sdl2-orbis-source.lock.json")
REPOSITORY = "orbis-ports/SDL2"
TOP = {"LICENSE.txt", "CREDITS.txt", "README-SDL.txt", "README.md", "WhatsNew.txt",
       "orbis/CMakeLists.txt", "src/video/yuv2rgb/LICENSE"}
MAX_FILE = 1024 * 1024
MAX_TOTAL = 16 * 1024 * 1024


def allowed_source(name):
    path = PurePosixPath(name)
    if (path.as_posix() != name or path.is_absolute() or ".." in path.parts
            or not re.fullmatch(r"[A-Za-z0-9_./+-]+", name)):
        return False
    if name in TOP:
        return True
    if path.parts[0] == "include":
        return path.suffix in (".h", ".in") and not path.name.startswith("SDL_test")
    return (path.parts[0] == "src" and "test" not in path.parts
            and path.suffix in (".c", ".h", ".inc", ".inl"))


def validate(lock):
    if (lock.get("schema_version") != 1 or lock.get("repository") != REPOSITORY
            or not re.fullmatch(r"[0-9a-f]{40}", lock.get("commit", ""))):
        raise ValueError("Référence SDL2 Orbis invalide")
    files = lock.get("files")
    if not isinstance(files, dict) or not TOP <= files.keys() or not 1 <= len(files) <= 500:
        raise ValueError("Inventaire de sources incomplet ou hors budget")
    for name, record in files.items():
        if (not allowed_source(name) or not isinstance(record, dict)
                or not re.fullmatch(r"[a-f0-9]{40}", record.get("blob", ""))
                or type(record.get("bytes")) is not int or not 0 < record["bytes"] <= MAX_FILE):
            raise ValueError(f"Source interdite ou non attestée : {name}")
    if sum(record["bytes"] for record in files.values()) > MAX_TOTAL:
        raise ValueError("Budget de sources dépassé")
    identity = lock.get("source_inventory_sha256")
    if identity is not None and not re.fullmatch(r"[a-f0-9]{64}", identity):
        raise ValueError("Identité SHA-256 de l'inventaire invalide")
    return files


def verified_bytes(name, data, record):
    if len(data) != record["bytes"] or hashlib.sha1(
            f"blob {len(data)}\0".encode() + data).hexdigest() != record["blob"]:
        raise ValueError(f"Blob Git source différent : {name}")
    # Les chemins et types autorisés sont du code/texte uniquement.
    if b"\0" in data:
        raise ValueError(f"Source binaire refusée : {name}")
    return hashlib.sha256(data).hexdigest()


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise ValueError("Redirection de source SDL2 interdite")


def fetch(name, record, commit, opener=None):
    url = f"https://raw.githubusercontent.com/{REPOSITORY}/{commit}/{quote(name, safe='/')}"
    opener = opener or build_opener(NoRedirect())
    for attempt in range(2):
        try:
            with opener.open(Request(url, headers={"Accept-Encoding": "identity",
                                                    "User-Agent": "PS4-Kit source"}), timeout=12) as response:
                if response.status != 200 or response.geturl() != url:
                    raise ValueError(f"Réponse source inattendue : {name}")
                data = response.read(record["bytes"] + 1)
            verified_bytes(name, data, record)
            return data
        except (URLError, TimeoutError) as error:
            if attempt:
                raise ValueError(f"Source indisponible : {name}") from error
            time.sleep(0.5)
    raise AssertionError("Requête source non terminée")


def inspect_sources(directory, lock):
    """Inventaire strict des blobs présents ; seul un sous-ensemble exact est admis."""
    files = validate(lock)
    if not directory.is_dir() or directory.resolve() != directory:
        raise ValueError("Répertoire de sources absent ou redirigé")
    entries = list(directory.rglob("*"))
    if any(p.is_symlink() or not (p.is_dir() or p.is_file()) for p in entries):
        raise ValueError("Entrée de source non régulière")
    actual = {p.relative_to(directory).as_posix() for p in entries if p.is_file()}
    if not actual <= files.keys():
        raise ValueError("Inventaire exact de sources différent")
    hashes = {}
    for name in sorted(actual):
        path = directory / name
        record = files[name]
        if path.stat().st_size != record["bytes"]:
            raise ValueError(f"Taille source différente : {name}")
        hashes[name] = verified_bytes(name, path.read_bytes(), record)
    return hashes


def verify(directory, lock):
    files = validate(lock)
    hashes = inspect_sources(directory, lock)
    if hashes.keys() != files.keys():
        raise ValueError("Inventaire exact de sources incomplet")
    identity = hashlib.sha256("".join(
        digest + "  " + name + "\n" for name, digest in sorted(hashes.items())).encode()).hexdigest()
    if lock.get("source_inventory_sha256") not in (None, identity):
        raise ValueError("SHA-256 de l'inventaire source différent")
    return identity


def acquire(directory, lock, *, download=False, downloader=fetch):
    files = validate(lock)
    directory = directory.absolute()
    parent = directory.parent
    if not parent.is_dir() or parent.resolve() != parent or directory.resolve() != directory:
        raise ValueError("Destination non canonique")
    if any((path / "sdk-manifest.json").exists() for path in (parent, *parent.parents)):
        raise ValueError("Ne pas installer les sources dans le SDK")
    present = directory.exists() or directory.is_symlink()
    previous = inspect_sources(directory, lock) if present else {}
    missing = {name: record for name, record in files.items() if name not in previous}
    if not missing:
        return verify(directory, lock)
    if not download:
        raise ValueError("Sources absentes ou incomplètes ; utiliser --download explicitement")
    # Télécharger seulement les blobs absents, sans réécrire les sources existantes.
    # Une publication interrompue reste un sous-ensemble exact, vérification totale requise.
    with tempfile.TemporaryDirectory(prefix=".sdl2-source-", dir=parent) as temporary:
        stage = Path(temporary) / "source"
        stage.mkdir()
        def copy(item):
            name, record = item
            data = downloader(name, record, lock["commit"])
            verified_bytes(name, data, record)
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as out:
                out.write(data)
        with ThreadPoolExecutor(max_workers=8) as pool:
            tasks = [pool.submit(copy, item) for item in missing.items()]
            try:
                for task in as_completed(tasks):
                    task.result()
            except BaseException:
                for task in tasks:
                    task.cancel()
                raise
        staged = inspect_sources(stage, lock)
        if staged.keys() != missing.keys():
            raise ValueError("Sources récupérées incomplètes")
        if present:
            if inspect_sources(directory, lock) != previous:
                raise ValueError("Sources modifiées pendant l'acquisition")
            for name in sorted(missing):
                target = directory / name
                target.parent.mkdir(parents=True, exist_ok=True)
                if target.parent.resolve() != target.parent:
                    raise ValueError("Chemin de source redirigé")
                # Publication atomique exclusive par blob, même sur reprise.
                os.link(stage/name, target, follow_symlinks=False)
        else:
            verify(stage, lock)
            if directory.exists() or directory.is_symlink():
                raise ValueError("Destination créée pendant l'acquisition")
            stage.rename(directory)
        return verify(directory, lock)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--download", action="store_true")
    args = parser.parse_args()
    try:
        lock = json.loads(LOCK.read_text())
        files = validate(lock)
        directory = args.directory.absolute()
        if args.download and (not directory.exists() or inspect_sources(directory, lock).keys() != files.keys()):
            guard = runpy.run_path(str(LOCK.parents[1] / "scripts/disk_guard.py"))
            guard["admit_build"](directory.parent, MAX_TOTAL + 16 * 1024 * 1024)
        identity = acquire(directory, lock, download=args.download)
        print(f"{len(files)} sources, {sum(x['bytes'] for x in files.values())} octets ; SHA-256 inventaire {identity}")
    except (OSError, ValueError, TypeError, KeyError) as error:
        parser.exit(1, f"Sources SDL2 refusées : {error}\n")


if __name__ == "__main__":
    main()
