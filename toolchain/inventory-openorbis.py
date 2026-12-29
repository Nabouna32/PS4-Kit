#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Comparer les fichiers de la distribution épinglée à un export vérifié."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import sys
import tarfile


REFERENCE = Path(__file__).resolve().parents[1] / "docs/evidence/openorbis-0.5.4.tsv"
COLUMNS = ("État", "Chemin OpenOrbis 0.5.4", "Chemin PS4 Kit")


# Ces familles sont des sources, exemples ou outils de distribution, pas des
# interfaces de liaison de l'export. Toute nouvelle famille exige une revue.
HOST_PREFIXES = ("samples/", "src/", "bin/", "extra/", "docs/", "scripts/", "tests/", "build/")
HOST_FILES = {"CHANGELOG.md", "CONTRIBUTING.md", "DOCKER.md", "Dockerfile",
              "README.md", "lib/README.md", "logo.png"}


def excluded_state(path):
    if path.startswith("include/c++/") or (path.startswith("lib/") and path.endswith((".o", "libc++experimental.a"))):
        return "hors runtime LLVM du Kit"
    if path.startswith("include/stb/"):
        return "annexe stb"
    if path.startswith(HOST_PREFIXES) or path in HOST_FILES:
        return "hors export"
    raise ValueError(f"Famille OpenOrbis non qualifiée : {path}")


def compare(archive, manifest):
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != manifest["openorbis_sha256"]:
            raise ValueError("Archive différente de celle utilisée pour cet export")
    prefix = "OpenOrbis/PS4Toolchain/"
    rows = {}
    with tarfile.open(archive, "r|gz") as source:
        for member in source:
            if member.isdir():
                continue
            if not member.isfile() or not member.name.startswith(prefix):
                raise ValueError(f"Entrée inattendue {member.name}")
            path = member.name[len(prefix):]
            if path in rows:
                raise ValueError(f"Doublon {path}")
            target = "licenses/OpenOrbis-LICENSE" if path == "LICENSE" else path
            entry = manifest["files"].get(target)
            if entry:
                digest = hashlib.file_digest(source.extractfile(member), "sha256").hexdigest()
                state = "identique" if digest == entry["sha256"] else "différent"
            else:
                state = excluded_state(path)
            rows[path] = (state, path, target if entry else "—")
    return sorted(rows.values())


def check_coverage(rows, reference=REFERENCE):
    with reference.open(encoding="utf-8", newline="") as stream:
        reader = csv.reader(stream, delimiter="\t")
        if tuple(next(reader, ())) != COLUMNS:
            raise ValueError("En-tête de référence OpenOrbis incorrect")
        expected = [tuple(row) for row in reader]
    if len({path for _, path, _ in expected}) != len(expected):
        raise ValueError("Chemin OpenOrbis dupliqué dans la référence")
    if sorted(expected) != sorted(rows):
        changes = sorted(set(expected) ^ set(rows))
        sample = ", ".join(sorted({row[1] for row in changes})[:8])
        raise ValueError(f"Couverture OpenOrbis différente ({len(expected)} attendus, "
                         f"{len(rows)} observés) {sample}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("sdk", type=Path)
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(COLUMNS)
    manifest = json.loads((args.sdk / "sdk-manifest.json").read_text())
    writer.writerows(compare(args.archive, manifest))
