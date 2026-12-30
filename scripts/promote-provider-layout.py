#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Introduire un chemin actif pour un paquet historique déjà attesté, sans rebuild."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(KIT / "scripts/promote-provider.py"))
require = P["require"]


def parse_notes(values):
    notes = {}
    for value in values:
        name, sep, fingerprint = value.partition("=")
        require(sep and re.fullmatch(r"(?:[a-z0-9][a-z0-9-]*\.log|provenance\.txt)", name)
                and P["HEX"].fullmatch(fingerprint) and name not in notes,
                "Note historique non canonique")
        notes[name] = fingerprint
    return notes


def legacy_inventory(source, specs, notes):
    if not notes:
        return P["verified_inventory"](source, specs)
    # Les notes explicites sont des preuves historiques conservées sur place,
    # pas des artefacts d'un paquet. Vérifier chaque fermeture complète et
    # refuser toutes les entrées supplémentaires, y compris au niveau racine.
    require(parse_notes([f"{k}={v}" for k, v in notes.items()]) == notes,
            "Notes historiques non canoniques")
    profiles = {}
    for name, fingerprint in specs.items():
        profile, relative = name.split("/", 1)
        require(profile in ("host", "debug", "release"),
                "Disposition avec notes incompatible")
        profiles.setdefault(profile, {})[relative] = fingerprint
    inventory = {}
    for profile, entries in profiles.items():
        verified = P["verified_inventory"](source / profile, entries)
        inventory.update({f"{profile}/{name}": fingerprint for name, fingerprint in verified.items()})
    for name, fingerprint in notes.items():
        require(P["digest"](source / name) == fingerprint, "Note historique divergente")
    require(P["files"](source) == inventory.keys() | notes.keys(),
            "Inventaire historique non attesté")
    return inventory


def plan(family, revision, specs, notes=None):
    require(family.is_absolute() and family.is_dir() and family.resolve() == family
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name),
            "Racine de fournisseur non canonique")
    require(re.fullmatch(r"[a-f0-9]{40}", revision), "Commit historique invalide")
    require(not any(P["present"](family / name) for name in ("active", "candidate")),
            "Un fournisseur actif ou un candidat existe déjà")
    source = family / revision
    notes = {} if notes is None else notes
    inventory = legacy_inventory(source, specs, notes)
    require(source.stat().st_dev == family.stat().st_dev, "Volume source différent")
    return {"family": str(family), "source": str(source), "revision": revision,
            "incoming": specs, "retained_notes": notes, "files": len(inventory),
            "logical_bytes": sum((source / name).stat().st_size for name in inventory)}


def promote(expected):
    family = Path(expected["family"])
    specs = expected["incoming"]
    require(plan(family, expected["revision"], specs, expected["retained_notes"]) == expected, "Source ou plan modifié")
    source = Path(expected["source"])
    inventory = legacy_inventory(source, specs, expected["retained_notes"])
    # La transaction n'altère jamais la source historique. Les preuves exactes
    # restent utilisables par les consommateurs qui référencent encore ce chemin.
    with tempfile.TemporaryDirectory(prefix=".layout-", dir=family) as work:
        staging = Path(work) / "tree"
        staging.mkdir()
        for name in sorted(inventory):
            src, dst = source / name, staging / name
            require(src.resolve() == src and not src.is_symlink(), "Source redirigée")
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dst, follow_symlinks=False)
        require(P["verified_inventory"](staging, specs) == inventory, "Copie divergente")
        require(plan(family, expected["revision"], specs, expected["retained_notes"]) == expected, "Source ou plan modifié")
        staging.rename(family / "candidate")
    result = P["apply"](P["inspect"](family, specs, None))
    require(legacy_inventory(source, specs, expected["retained_notes"]) == inventory, "Source historique modifiée")
    return dict(result, source_revision=expected["revision"], source_preserved=True,
                logical_bytes=expected["logical_bytes"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--family", type=Path, required=True)
    parser.add_argument("--source-build", required=True, metavar="COMMIT")
    parser.add_argument("--incoming", action="append", required=True, metavar="MANIFEST=SHA256")
    parser.add_argument("--retained-note", action="append", default=[], metavar="NOM=SHA256")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        specs = P["parse_specs"](args.incoming)
        expected = plan(args.family, args.source_build, specs, parse_notes(args.retained_note))
        if args.apply:
            require(os.environ.get("PS4_KIT_DISK_GUARD") in (None, "required"),
                    "Mode d'admission invalide")
            os.environ["PS4_KIT_DISK_GUARD"] = "required"
            admit = runpy.run_path(str(KIT / "scripts/disk_guard.py"))["admit_build"]
            admit(args.family, expected["logical_bytes"], (Path(expected["source"]),))
            P["SDK"]["repo_main"]()
            subprocess.run(["git", "merge-base", "--is-ancestor", args.source_build, "HEAD"],
                           cwd=KIT, check=True)
            result = promote(expected)
        else:
            result = dict(expected, status="PLAN_READ_ONLY")
        print(json.dumps(result, indent=2))
    except (OSError, ValueError, TypeError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Disposition fournisseur refusée : {error}\n")


if __name__ == "__main__":
    main()
