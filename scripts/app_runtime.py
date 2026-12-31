#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contrôle hôte commun du runtime applicatif, sans écriture ni copie."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import xml.etree.ElementTree as ET

LOCK = Path(__file__).with_name("app-runtime.lock.json")
REQUIRED = {"libc.prx", "libSceFios2.prx"}


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def exact_file(path, expected):
    return (path.is_file() and not path.is_symlink() and
            path.stat().st_size == expected["bytes"] and digest(path) == expected["sha256"])


def check(stage, lock):
    if set(lock["members"]) != REQUIRED:
        raise ValueError("Verrou incomplet des modules runtime")
    dest = stage / "sce_module"
    if not stage.is_dir() or stage.resolve() != stage or not dest.is_dir() or dest.is_symlink():
        raise ValueError("Stage ou sce_module absent/redirigé")
    for name, meta in lock["members"].items():
        if not exact_file(dest / name, meta):
            raise ValueError(f"Module runtime obligatoire absent ou différent: {name}")
    return {name: meta["sha256"] for name, meta in lock["members"].items()}


def check_manifest(stage, gp4, lock):
    """Les deux entrées exactes doivent survivre à la génération du GP4."""
    result = check(stage, lock)
    if not gp4.is_file() or gp4.is_symlink():
        raise ValueError("Manifeste GP4 absent ou redirigé")
    targets = {"sce_module/" + name: stage / "sce_module" / name for name in REQUIRED}
    seen = set()
    for _, node in ET.iterparse(gp4, events=("end",)):
        if node.tag == "file":
            label = node.get("targ_path", "")
            candidate = str(PurePosixPath(label))
            if candidate in targets:
                if label != candidate or candidate in seen:
                    raise ValueError(f"Entrée runtime ambiguë dans le GP4: {label}")
                raw = node.get("orig_path", "")
                if not raw:
                    raise ValueError(f"Source runtime absente dans le GP4: {label}")
                source = Path(raw)
                if not source.is_absolute():
                    source = stage / source
                if source != targets[candidate] or source.is_symlink():
                    raise ValueError(f"Source runtime différente du stage dans le GP4: {label}")
                seen.add(candidate)
        node.clear()
    missing = targets.keys() - seen
    if missing:
        raise ValueError("Entrées runtime manquantes dans le GP4: " + ", ".join(sorted(missing)))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--gp4", type=Path,
                        help="Contrôler aussi les entrées du manifeste de packaging")
    args = parser.parse_args()
    try:
        lock = json.loads(LOCK.read_text())
        result = check_manifest(args.stage, args.gp4, lock) if args.gp4 else check(args.stage, lock)
    except (OSError, ValueError, KeyError, ET.ParseError) as error:
        parser.exit(1, f"Contrôle runtime refusé: {error}\n")
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
