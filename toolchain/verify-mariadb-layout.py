#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation du repack MariaDB : seulement deux métadonnées changent."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import sys

toolchain = Path(__file__).resolve().parent
manifest_name = "share/mariadb-artifacts.sha256"
layout_changes = {"lib/pkgconfig/libmariadb.pc", "lib/cmake/MariaDB/MariaDBConfig.cmake"}
lock_path = toolchain / "mariadb-layout-compatibility.json"

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def verify(root, mode):
    records = {}
    manifest = root / manifest_name
    if not manifest.is_file() or manifest.is_symlink():
        raise ValueError("Manifeste MariaDB absent ou redirigé")
    for line in manifest.read_text().splitlines():
        match = re.fullmatch(r"([0-9a-f]{64})  \./(.+)", line)
        if not match:
            raise ValueError("Entrée de manifeste MariaDB invalide")
        sha, name = match.groups()
        relative = PurePosixPath(name)
        if relative.is_absolute() or ".." in relative.parts or relative.as_posix() != name or name in records or name == manifest_name:
            raise ValueError(f"Chemin de manifeste MariaDB invalide : {name}")
        path = root / name
        if not path.is_file() or path.is_symlink() or not path.resolve(strict=True).is_relative_to(root) or digest(path) != sha:
            raise ValueError(f"Fichier MariaDB non attesté : {name}")
        records[name] = sha
    paths = list(root.rglob("*"))
    if any(path.is_symlink() for path in paths):
        raise ValueError("Lien symbolique MariaDB non autorisé")
    files = {path.relative_to(root).as_posix() for path in paths if path.is_file()}
    if files != set(records) | {manifest_name}:
        raise ValueError("Inventaire MariaDB différent")
    if (root / "share/mariadb-profile").read_text().strip() != mode:
        raise ValueError("Profil MariaDB différent")
    return records

def main():
    if len(sys.argv) not in (3, 4) or sys.argv[1] not in ("host", "debug", "release"):
        raise ValueError("Usage : verify-mariadb-layout.py MODE OLD_PREFIX [NEW_PREFIX]")
    mode = sys.argv[1]
    old = Path(sys.argv[2]).resolve(strict=True)
    lock = json.loads(lock_path.read_text())
    if lock["schema_version"] != 1 or set(lock["changed_metadata"]) != layout_changes:
        raise ValueError("Contrat de repack MariaDB différent")
    profile = lock["profiles"][mode]
    if digest(old / manifest_name) != profile["original_manifest_sha256"]:
        raise ValueError("Identité historique MariaDB non attestée")
    before = verify(old, mode)
    print(f"MariaDB {mode} historique : {len(before)} fichiers et manifeste intègres")
    if len(sys.argv) == 4:
        new = Path(sys.argv[3]).resolve(strict=True)
        if old == new:
            raise ValueError("Le repack doit être distinct")
        if digest(new / manifest_name) != profile["repack_manifest_sha256"]:
            raise ValueError("Identité repack MariaDB non attestée")
        after = verify(new, mode)
        if before.keys() != after.keys() or {name for name in before if before[name] != after[name]} != layout_changes:
            raise ValueError("Delta MariaDB non borné aux deux métadonnées")
        print(f"MariaDB {mode} : seulement PC et CMake modifiés, {len(after)-len(layout_changes)} fichiers inchangés")
        print(f"Nouveau manifeste SHA-256 {digest(new / manifest_name)}")

if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"Attestation MariaDB refusée : {error}")
