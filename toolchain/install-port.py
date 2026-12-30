#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer les composants facultatifs du Kit hors du sysroot actif."""
import argparse
import hashlib
import json
import os
import runpy
import stat
from contextlib import contextmanager
from pathlib import Path
import tempfile
import tarfile
import zipfile

GLM_LOCK = Path(__file__).with_name("glm.lock.json")
GLM_URL = json.loads(GLM_LOCK.read_text())["url"]


TOML_LOCK = Path(__file__).with_name("tomlplusplus.lock.json")
TOML_URL = json.loads(TOML_LOCK.read_text())["url"]
EARCUT_LOCK = Path(__file__).with_name("earcut.lock.json")
EARCUT_URL = json.loads(EARCUT_LOCK.read_text())["url"]
FAST_FLOAT_LOCK = Path(__file__).with_name("fast-float.lock.json")
FAST_FLOAT_URL = json.loads(FAST_FLOAT_LOCK.read_text())["url"]
MAX_SOURCE_BYTES = 256 * 1024 * 1024


@contextmanager
def archive_stream(archive):
    archive = archive.absolute()
    if not archive.is_file() or archive.is_symlink() or archive.resolve() != archive:
        raise ValueError("Source explicite non redirigée requise")
    fd = os.open(archive, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as stream:
        info = os.fstat(stream.fileno())
        if not stat.S_ISREG(info.st_mode) or not 0 < info.st_size <= MAX_SOURCE_BYTES:
            raise ValueError("Source non régulière, vide ou hors budget")
        yield stream


def header_metadata(files, lock, name, display, target, description, lock_path, cxx=None, cmake_name=None):
    """Métadonnées communes des ports d'en-têtes ; pas de binaire par mode."""
    version = lock["version"]
    files = dict(files)
    config = f"""# PS4 Kit - {display} {version} ({lock['license']})
if(TARGET {target})
  message(FATAL_ERROR "{target} existe deja")
endif()
add_library({target} INTERFACE IMPORTED)
set_target_properties({target} PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${{CMAKE_CURRENT_LIST_DIR}}/include")
"""
    if cxx:
        config += f"set_property(TARGET {target} PROPERTY INTERFACE_COMPILE_FEATURES {cxx})\n"
    cmake_name = cmake_name or name
    files[Path(f"{cmake_name}Config.cmake")] = config.encode()
    files[Path(f"{cmake_name}ConfigVersion.cmake")] = f"""set(PACKAGE_VERSION "{version}")
if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_EXACT TRUE)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
else()
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
endif()
""".encode()
    files[Path(f"lib/pkgconfig/{name}.pc")] = f"""prefix=${{pcfiledir}}/../..
includedir=${{prefix}}/include
Name: {name}
Description: {description}
Version: {version}
Cflags: -I${{includedir}}
Libs:
""".encode()
    files[Path(f"share/{name}.lock.json")] = lock_path.read_bytes()
    files[Path(f"share/{name}-profile")] = b"header-only\n"
    files[Path(f"share/{name}-artifacts.sha256")] = "\n".join(
        f"{hashlib.sha256(content).hexdigest()}  ./{path.as_posix()}"
        for path, content in sorted(files.items(), key=lambda item: item[0].as_posix())
    ).encode() + b"\n"
    return files


def glm_metadata(files, lock):
    return header_metadata(files, lock, "glm", "GLM", "glm::glm",
                           "OpenGL Mathematics headers", GLM_LOCK)


def tomlplusplus(archive):
    lock = json.loads(TOML_LOCK.read_text())
    with archive_stream(archive) as stream:
        header = stream.read(MAX_SOURCE_BYTES + 1)
    if len(header) > MAX_SOURCE_BYTES:
        raise ValueError("Source hors budget")
    if hashlib.sha256(header).hexdigest() != lock["sha256"]:
        raise ValueError(f"Empreinte incorrecte, en-tête attendu {TOML_URL}")
    notice = TOML_LOCK.with_name("tomlplusplus.LICENSE").read_bytes()
    if hashlib.sha256(notice).hexdigest() != lock["license_sha256"]:
        raise ValueError("Empreinte de notice toml++ incorrecte")
    return header_metadata({
        Path("include/toml++/toml.hpp"): header,
        Path("licenses/tomlplusplus/LICENSE"): notice,
    }, lock, "tomlplusplus", "toml++", "tomlplusplus::tomlplusplus",
       "TOML parser and serializer headers", TOML_LOCK, cxx="cxx_std_17")


def locked_tar_files(archive, lock, root, destinations):
    """Lire uniquement les fichiers explicitement verrouillés par SHA et blob."""
    if set(destinations) != set(lock["files"]):
        raise ValueError("Inventaire de sources incomplet")
    with archive_stream(archive) as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != lock["sha256"]:
            raise ValueError(f"Empreinte incorrecte, archive attendue {lock['url']}")
        stream.seek(0)
        files = {}
        with tarfile.open(fileobj=stream, mode="r:gz") as source:
            names = [entry.name for entry in source.getmembers()]
            for name, dest in destinations.items():
                member_name = root + "/" + name
                if names.count(member_name) != 1:
                    raise ValueError("Membre source absent ou ambigu")
                member = source.getmember(member_name)
                record = lock["files"][name]
                if not member.isfile() or not 0 < member.size <= 1024*1024:
                    raise ValueError("Fichier source non régulier ou hors budget")
                data = source.extractfile(member).read()
                if (hashlib.sha256(data).hexdigest() != record["sha256"]
                        or hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest() != record["blob"]):
                    raise ValueError("Blob source différent")
                files[dest] = data
    return files


def earcut(archive):
    lock = json.loads(EARCUT_LOCK.read_text())
    files = locked_tar_files(archive, lock, "earcut.hpp-" + lock["commit"], {
        "include/mapbox/earcut.hpp": Path("include/mapbox/earcut.hpp"),
        "LICENSE": Path("licenses/earcut/LICENSE"),
    })
    return header_metadata(files, lock, "earcut", "Earcut", "earcut::earcut",
                           "Polygon triangulation headers", EARCUT_LOCK, cxx="cxx_std_17")


def fast_float(archive):
    lock = json.loads(FAST_FLOAT_LOCK.read_text())
    destinations = {}
    for name in lock["files"]:
        if name.startswith("include/fast_float/") and Path(name).suffix == ".h":
            destinations[name] = Path(name)
        elif name in ("AUTHORS", "CONTRIBUTORS", "LICENSE-APACHE", "LICENSE-BOOST", "LICENSE-MIT"):
            destinations[name] = Path("licenses/fast-float") / name
        else:
            raise ValueError("Source fast_float inattendue")
    files = locked_tar_files(archive, lock, "fast_float-" + lock["commit"], destinations)
    return header_metadata(files, lock, "fast-float", "fast_float", "FastFloat::fast_float",
                           "Locale-independent numerical parsing headers", FAST_FLOAT_LOCK,
                           cxx="cxx_std_11", cmake_name="FastFloat")


def glm(archive):
    lock = json.loads(GLM_LOCK.read_text())
    with archive_stream(archive) as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != lock["sha256"]:
            raise ValueError(f"Empreinte incorrecte, archive attendue {GLM_URL}")
        with zipfile.ZipFile(stream) as source:
            files = {Path("include") / path.relative_to("glm"): source.read(info)
                     for info in source.infolist() if not info.is_dir()
                     and (path := Path(info.filename)).is_relative_to("glm/glm")
                     and path.suffix in (".hpp", ".h", ".inl")}
            notice = source.read("glm/copying.txt")
            if hashlib.sha256(notice).hexdigest() != lock["license_sha256"]:
                raise ValueError("Empreinte de notice GLM incorrecte")
            if len(files) != lock["header_count"]:
                raise ValueError("Inventaire GLM inattendu")
            files[Path("licenses/glm/copying.txt")] = notice
    return glm_metadata(files, lock)


def check_destination(files, destination):
    for name in files:
        if name.is_absolute() or ".." in name.parts:
            raise ValueError("Chemin de composant invalide")
    if destination.resolve() != destination or any(
            (parent / "sdk-manifest.json").exists() for parent in (destination, *destination.parents)):
        raise ValueError("Choisir un dossier distinct du SDK, sans redirection")
    if destination.exists():
        entries = list(destination.rglob("*"))
        if (not destination.is_dir() or any(p.is_symlink() for p in entries)
                or {p.relative_to(destination) for p in entries if not p.is_dir()} != files.keys()
                or any(not (destination / p).is_file() or (destination / p).read_bytes() != content
                       for p, content in files.items())):
            raise ValueError("Destination différente ou altérée, aucun fichier remplacé")
        return True
    ancestor = destination.parent
    while not ancestor.exists():
        ancestor = ancestor.parent
    if not ancestor.is_dir():
        raise ValueError("Parent de destination invalide")
    return False


def install(files, destination):
    if check_destination(files, destination):
        return "Cache vérifié"
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        stage = Path(tmp) / "port"
        for name, content in files.items():
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        stage.rename(destination)
    return "Installation terminée"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, epilog=GLM_URL + "\n" + TOML_URL + "\n" + EARCUT_URL + "\n" + FAST_FLOAT_URL)
    parser.add_argument("component", choices=["glm", "tomlplusplus", "earcut", "fast-float"])
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--check-only", action="store_true",
                        help="Vérifier la source et la destination sans écrire")
    args = parser.parse_args()
    try:
        factory = {"glm": glm, "tomlplusplus": tomlplusplus, "earcut": earcut, "fast-float": fast_float}[args.component]
        files = factory(args.archive)
        destination = args.output.absolute()
        cached = check_destination(files, destination)
        if args.check_only:
            print("Source et destination conformes ; " +
                  ("cache exact" if cached else "nouveau paquet possible") +
                  " ; aucune écriture.")
        elif cached:
            print("Cache vérifié", destination)
        else:
            guard = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/disk_guard.py"))
            # Un paquet ne contient qu'un en-tête par chemin et ses métadonnées.
            # Réserver une marge d'écriture pour les arrondis des blocs/répertoires.
            peak = sum(map(len, files.values())) + len(files) * 65536 + 16 * 1024 * 1024
            guard["admit_build"](destination.parent, peak)
            print(install(files, destination), destination)
    except (OSError, ValueError, KeyError, tarfile.TarError, zipfile.BadZipFile) as error:
        parser.error(str(error))
