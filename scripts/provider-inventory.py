#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier les manifestes de fournisseurs sans modifier leurs fichiers."""
import hashlib
from pathlib import Path, PurePosixPath
import re


def require(condition, message):
    if not condition:
        raise ValueError(message)


HEX = re.compile(r"[0-9a-f]{64}")
MODES = {"host", "debug", "release", "common"}


def digest(path):
    require(path.is_file() and path.resolve() == path, f"Fichier redirigé ou absent : {path}")
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def canonical_rel(value):
    path = PurePosixPath(value)
    require(not path.is_absolute() and ".." not in path.parts
            and path.as_posix() == value and path.parts,
            f"Chemin de manifeste non canonique : {value}")
    return path


def parse_specs(specs):
    result = {}
    for specification in specs:
        name, sep, checksum = specification.partition("=")
        path = canonical_rel(name)
        require(sep and HEX.fullmatch(checksum) and name not in result
                and len(path.parts) >= 3 and path.parts[0] in MODES
                and path.parent.name == "share" and path.name.endswith("-artifacts.sha256"),
                f"Identité de paquet invalide : {specification}")
        result[name] = checksum
    require(result, "Au moins un manifeste attesté est requis")
    common_specs(result)
    return result


def common_specs(specs):
    common = [PurePosixPath(name) for name in specs if PurePosixPath(name).parts[0] == "common"]
    if common:
        require(len(common) == len(specs) == 1 and len(common[0].parts) == 3,
                "Un seul paquet header-only common, sans autre profil")


# Certains paquets utilisent les noms de métadonnées CMake/PC
# amont, distincts de leur label Kit. Liste fermée, uniquement du texte.
COMMON_METADATA = {
    "fast-float": {"FastFloatConfig.cmake", "FastFloatConfigVersion.cmake"},
    "nlohmann-json": {
        "lib/pkgconfig/nlohmann_json.pc",
        "share/cmake/nlohmann_json/nlohmann_jsonConfig.cmake",
        "share/cmake/nlohmann_json/nlohmann_jsonConfigVersion.cmake",
        "share/cmake/nlohmann_json/nlohmann_jsonTargets.cmake",
    },
    "utfcpp": {
        "lib/pkgconfig/utf8cpp.pc",
        "share/utf8cpp/cmake/utf8cppConfig.cmake",
        "share/utf8cpp/cmake/utf8cppConfigVersion.cmake",
        "share/utf8cpp/cmake/utf8cppTargets.cmake",
    },
}


def verify_header_only(directory, package, manifest_name, listed):
    label = Path(manifest_name).name.removesuffix("-artifacts.sha256")
    require(re.fullmatch(r"[a-z0-9][a-z0-9-]*", label), "Nom common invalide")
    marker = package / "share" / (label + "-profile")
    require(marker.relative_to(directory).as_posix() in listed
            and marker.read_text() == "header-only\n", "Profil header-only absent")
    header_count = 0
    for name in listed:
        path = directory / name
        relative = path.relative_to(package).as_posix()
        header = relative.startswith("include/") and path.suffix in (
            ".h", ".hpp", ".hxx", ".inl", ".ipp", ".tcc", ".inc")
        metadata = relative in (
            label + "Config.cmake", label + "ConfigVersion.cmake",
            "lib/pkgconfig/" + label + ".pc", "share/" + label + ".lock.json",
            "share/" + label + "-profile", "share/" + label + "-artifacts.sha256")
        metadata = metadata or relative in COMMON_METADATA.get(label, ())
        notice = relative.startswith(("licenses/" + label + "/", "share/licenses/" + label + "/"))
        require(header or metadata or notice, f"Fichier non header-only : {relative}")
        require(not path.stat().st_mode & 0o111, f"Fichier exécutable common : {relative}")
        data = path.read_bytes()
        require(bytes([0]) not in data, f"Fichier binaire common : {relative}")
        try:
            data.decode("utf-8")
        except UnicodeError as error:
            raise ValueError(f"Fichier non textuel common : {relative}") from error
        header_count += header
    require(header_count > 0, "Aucun en-tête common")


def verify_common(directory, manifest_name, listed):
    verify_header_only(directory, directory / "common", manifest_name, listed)


def files(directory):
    require(directory.is_dir() and directory.resolve() == directory,
            f"Répertoire de fournisseur absent ou redirigé : {directory}")
    result = set()
    for path in directory.rglob("*"):
        require(not path.is_symlink() and (path.is_dir() or path.is_file()),
                f"Entrée non régulière : {path}")
        if path.is_file():
            result.add(path.relative_to(directory).as_posix())
    return result


def verified_inventory(directory, specs):
    common_specs(specs)
    expected = {}
    for name, checksum in specs.items():
        manifest = directory / name
        require(digest(manifest) == checksum, f"Manifeste différent : {manifest}")
        package = manifest.parent.parent
        listed = {name: checksum}
        for line in manifest.read_text().splitlines():
            match = re.fullmatch(r"([0-9a-f]{64})  (?:\./)?(.+)", line)
            require(match is not None, f"Format SHA256 non accepté : {manifest}")
            content_sha, relative = match.groups()
            path = package / canonical_rel(relative)
            item = path.relative_to(directory).as_posix()
            require(item not in listed and path != manifest, f"Entrée dupliquée : {item}")
            require(digest(path) == content_sha, f"Artefact modifié : {path}")
            listed[item] = content_sha
        require(len(listed) > 1, f"Manifeste vide : {manifest}")
        if PurePosixPath(name).parts[0] == "common":
            verify_common(directory, name, listed)
        require(not (expected.keys() & listed.keys()), "Fermetures de paquets superposées")
        expected.update(listed)
    require(files(directory) == expected.keys(), f"Inventaire non attesté : {directory}")
    return expected


def verify(directory, specs):
    return len(verified_inventory(directory, specs))
