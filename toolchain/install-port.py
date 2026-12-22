#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer les composants facultatifs du Kit hors du sysroot actif."""
import argparse
import hashlib
from pathlib import Path
import tempfile
import zipfile

GLM_URL = "https://github.com/g-truc/glm/releases/download/1.0.3/glm-1.0.3.zip"
GLM_SHA256 = "1c0a0fced9b0d87c7b7bc94e40be490cff6d4c83c25db8488d8f33754e7fdeb2"


def glm(archive):
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != GLM_SHA256:
            raise ValueError(f"Empreinte incorrecte, archive attendue {GLM_URL}")
        with zipfile.ZipFile(stream) as source:
            files = {Path("include") / path.relative_to("glm"): source.read(info)
                     for info in source.infolist() if not info.is_dir()
                     and (path := Path(info.filename)).is_relative_to("glm/glm")
                     and path.suffix in (".hpp", ".h", ".inl")}
            files[Path("licenses/glm/copying.txt")] = source.read("glm/copying.txt")
    files[Path("glmConfig.cmake")] = b"""# PS4 Kit - GLM 1.0.3 (MIT)
if(TARGET glm::glm)
  message(FATAL_ERROR "glm::glm existe deja")
endif()
add_library(glm::glm INTERFACE IMPORTED)
set_target_properties(glm::glm PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/include")
"""
    return files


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
