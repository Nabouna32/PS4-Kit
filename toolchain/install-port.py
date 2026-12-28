#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer les composants facultatifs du Kit hors du sysroot actif."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import zipfile

GLM_LOCK = Path(__file__).with_name("glm.lock.json")
GLM_URL = json.loads(GLM_LOCK.read_text())["url"]


def glm_metadata(files, lock):
    """Le paquet commun contient seulement les en-têtes et métadonnées relocalisables."""
    version = lock["version"]
    files = dict(files)
    files[Path("glmConfig.cmake")] = b"""# PS4 Kit - GLM 1.0.3 (MIT)
if(TARGET glm::glm)
  message(FATAL_ERROR "glm::glm existe deja")
endif()
add_library(glm::glm INTERFACE IMPORTED)
set_target_properties(glm::glm PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/include")
"""
    files[Path("glmConfigVersion.cmake")] = f"""set(PACKAGE_VERSION "{version}")
if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_EXACT TRUE)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
else()
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
endif()
""".encode()
    files[Path("lib/pkgconfig/glm.pc")] = f"""prefix=${{pcfiledir}}/../..
includedir=${{prefix}}/include
Name: glm
Description: OpenGL Mathematics headers
Version: {version}
Cflags: -I${{includedir}}
Libs:
""".encode()
    files[Path("share/glm.lock.json")] = GLM_LOCK.read_bytes()
    files[Path("share/glm-profile")] = b"header-only\n"
    files[Path("share/glm-artifacts.sha256")] = "".join(
        f"{hashlib.sha256(content).hexdigest()}  ./{path.as_posix()}\n"
        for path, content in sorted(files.items(), key=lambda item: item[0].as_posix())
    ).encode()
    return files


def glm(archive):
    lock = json.loads(GLM_LOCK.read_text())
    with archive.open("rb") as stream:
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


def install(files, destination):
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
        return "Cache vérifié"
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        stage = Path(tmp) / "port"
        for name, content in files.items():
            if name.is_absolute() or ".." in name.parts:
                raise ValueError("Chemin de composant invalide")
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        stage.rename(destination)
    return "Installation terminée"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, epilog=GLM_URL)
    parser.add_argument("component", choices=["glm"])
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        print(install(glm(args.archive), args.output.absolute()), args.output)
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        parser.error(str(error))
