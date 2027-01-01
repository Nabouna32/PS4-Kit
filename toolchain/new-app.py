#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Créer un projet Orbis minimal indépendant, sans modifier le SDK."""
import argparse
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SAMPLE = ROOT / "samples/hello-orbis"


def project_files(name, language="mixed"):
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,62}", name):
        raise ValueError("Nom de projet invalide (lettres, chiffres, _ ou -)")
    languages = {"mixed": ("C CXX", "main.cpp message.c", "c_std_11 cxx_std_17", "C/C++"),
                 "c": ("C", "main.c", "c_std_11", "C"),
                 "cpp": ("CXX", "main.cpp", "cxx_std_17", "C++")}
    if language not in languages:
        raise ValueError("Langage de projet invalide")
    cmake_lang, sources, standards, label = languages[language]
    cmake = f"""# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project({name} LANGUAGES {cmake_lang})
find_package(PS4Kit CONFIG REQUIRED)
add_executable(ps4_app {sources})
set_target_properties(ps4_app PROPERTIES OUTPUT_NAME {name})
target_compile_features(ps4_app PRIVATE {standards})
target_compile_options(ps4_app PRIVATE -Wall -Wextra -Werror)
"""
    presets = {
        "version": 3,
        "configurePresets": [
            {"name": mode, "generator": "Ninja",
             "binaryDir": "${sourceDir}/build/" + mode,
             "toolchainFile": "$env{PS4_KIT_SDK}/cmake/ps4-kit.cmake",
             "cacheVariables": {"CMAKE_BUILD_TYPE": mode.capitalize()}}
            for mode in ("debug", "release")
        ],
        "buildPresets": [{"name": mode, "configurePreset": mode}
                         for mode in ("debug", "release")],
    }
    readme = f"""# {name}

Projet {label} Orbis minimal. Le SDK reste externe au projet.

D'abord définir PS4_KIT_SDK vers un export PS4 Kit local vérifié et placer
la version LLVM requise dans PATH. Puis, depuis ce répertoire :

    cmake --preset debug
    cmake --build --preset debug

Pour un jalon Release seulement : cmake --preset release, puis
cmake --build --preset release. Le SDK impose un dossier par mode ; le
Debug reste incrémental. Aucun SDK ni téléchargement ne sont inclus.

Le binaire build/debug/{name} est un ELF Orbis, pas un PKG installable.
La liaison ne prouve pas l'exécution sur PS4.
"""
    files = {"CMakeLists.txt": cmake.encode(),
             "CMakePresets.json": (json.dumps(presets, indent=2)+"\n").encode(),
             ".gitignore": b"/build/\n/CMakeUserPresets.json\n",
             "README.md": readme.encode()}
    template_sources = {
        "mixed": {"main.cpp": "main.cpp", "message.c": "message.c"},
        "c": {"main.c": "main-c.c"},
        "cpp": {"main.cpp": "main-cpp.cpp"},
    }
    for filename, template in template_sources[language].items():
        source = SAMPLE / template
        if not source.is_file() or source.is_symlink():
            raise ValueError(f"Source du modèle absente ou redirigée : {template}")
        files[filename] = source.read_bytes()
    license_file = ROOT / "LICENSE"
    if not license_file.is_file() or license_file.is_symlink():
        raise ValueError("Notice du modèle absente ou redirigée")
    files["LICENSE"] = license_file.read_bytes()
    return files


def create(name, destination, language="mixed"):
    files = project_files(name, language)
    destination = destination.absolute()
    parent = destination.parent
    if not parent.is_dir() or parent.resolve() != parent:
        raise ValueError("Répertoire parent absent ou redirigé")
    if destination.exists() or destination.is_symlink() or destination.name in (".", ".."):
        raise ValueError("Destination déjà présente")
    if any((path / "sdk-manifest.json").exists() or (path / "sdk-manifest.json").is_symlink()
           for path in (parent, *parent.parents)):
        raise ValueError("Créer le projet hors de l'export SDK")
    destination.mkdir()
    for filename, content in files.items():
        with (destination / filename).open("xb") as out:
            out.write(content)
    return destination


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    parser.add_argument("destination", type=Path)
    parser.add_argument("--language", choices=("mixed", "c", "cpp"), default="mixed",
                        help="C/C++ mixte (défaut), C seul ou C++ seul")
    args = parser.parse_args()
    try:
        destination = create(args.name, args.destination, args.language)
        print(f"Projet créé : {destination}")
        print("Définir PS4_KIT_SDK puis cmake --preset debug depuis le projet.")
    except (OSError, ValueError) as error:
        parser.exit(1, f"Création refusée : {error}\n")


if __name__ == "__main__":
    main()
