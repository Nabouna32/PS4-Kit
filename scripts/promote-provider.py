#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Échanger les paquets attestés d'un fournisseur sans multiplier les préfixes."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import subprocess

KIT = Path(__file__).resolve().parents[1]
SDK = runpy.run_path(str(KIT / "scripts/promote-sdk.py"))
require = SDK["require"]
HEX = re.compile(r"[0-9a-f]{64}")
MODES = {"host", "debug", "release"}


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
    return result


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


def verify(directory, specs):
    expected = set()
    for name, checksum in specs.items():
        manifest = directory / name
        require(digest(manifest) == checksum, f"Manifeste différent : {manifest}")
        package = manifest.parent.parent
        listed = {name}
        for line in manifest.read_text().splitlines():
            match = re.fullmatch(r"([0-9a-f]{64})  (?:\./)?(.+)", line)
            require(match is not None, f"Format SHA256 non accepté : {manifest}")
            content_sha, relative = match.groups()
            path = package / canonical_rel(relative)
            item = path.relative_to(directory).as_posix()
            require(item not in listed and path != manifest, f"Entrée dupliquée : {item}")
            require(digest(path) == content_sha, f"Artefact modifié : {path}")
            listed.add(item)
        require(len(listed) > 1, f"Manifeste vide : {manifest}")
        require(not (expected & listed), "Fermetures de paquets superposées")
        expected.update(listed)
    require(files(directory) == expected, f"Inventaire non attesté : {directory}")
    return len(expected)


def present(path):
    return path.exists() or path.is_symlink()


def inspect(family, incoming, current):
    require(family.is_absolute() and family.resolve() == family and family.is_dir()
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name),
            "Racine de fournisseur non canonique")
    active, candidate = family / "active", family / "candidate"
    incoming_count = verify(candidate, incoming)
    require(candidate.stat().st_dev == family.stat().st_dev, "Volume candidat distinct")
    if current is None:
        require(not present(active), "Fournisseur actif déjà présent")
        previous_count = 0
    else:
        require(active.stat().st_dev == candidate.stat().st_dev, "Volume actif distinct")
        previous_count = verify(active, current)
        require(incoming != current, "Manifestes identiques : aucune promotion")
        require(set(current) == set(incoming), "Le candidat doit conserver les mêmes profils et paquets pour permettre le rollback")
    return dict(active=str(active), candidate=str(candidate), incoming=incoming, current=current,
                incoming_files=incoming_count, current_files=previous_count)


def apply(plan):
    active = Path(plan["active"])
    # Refaire le contrôle complet avant le renommage, sous le garde commun.
    require(inspect(active.parent, plan["incoming"], plan["current"]) == plan,
            "Plan périmé")
    candidate = Path(plan["candidate"])
    SDK["exchange"](active, candidate, plan["current"] is not None)
    verify(active, plan["incoming"])
    if plan["current"] is not None:
        verify(candidate, plan["current"])
    return dict(plan, status="PROMOTED_NOT_CONSUMER_VALIDATED",
                rollback=str(candidate) if plan["current"] is not None else None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--family", type=Path, required=True)
    parser.add_argument("--incoming", action="append", required=True, metavar="MANIFEST=SHA256")
    parser.add_argument("--current", action="append", required=True, metavar="MANIFEST=SHA256|absent")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        incoming = parse_specs(args.incoming)
        current = None if args.current == ["absent"] else parse_specs(args.current)
        if args.apply:
            require(os.environ.get("PS4_KIT_DISK_GUARD") in (None, "required"),
                    "Mode d'admission invalide")
            os.environ["PS4_KIT_DISK_GUARD"] = "required"
            admit = runpy.run_path(str(KIT / "scripts/disk_guard.py"))["admit_build"]
            admit(args.family, 1, (args.family / "candidate",))
            # Les preuves et recettes doivent déjà être intégrées sur Kit main.
            SDK["repo_main"]()
        plan = inspect(args.family, incoming, current)
        print(json.dumps(apply(plan) if args.apply else dict(plan, status="PLAN_READ_ONLY"), indent=2))
    except (OSError, ValueError, TypeError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Promotion fournisseur refusée : {error}\n")


if __name__ == "__main__":
    main()

