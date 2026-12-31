#!/usr/bin/env python3
"""Vérifier les modules runtime d'un stage privé, sans distribution implicite."""
import argparse
import hashlib
import json
from pathlib import Path
import tarfile

# La même validation est utilisée par le générateur et l'export SDK.
from app_runtime import LOCK, check, digest, exact_file


def install(stage, archive, lock):
    if not stage.is_dir() or stage.resolve() != stage:
        raise ValueError("Stage absent ou redirigé")
    if not archive.is_file() or archive.resolve() != archive or digest(archive) != lock["archive_sha256"]:
        raise ValueError("Archive locale différente du verrou")
    dest = stage / "sce_module"
    if dest.exists() and (not dest.is_dir() or dest.is_symlink()):
        raise ValueError("Dossier sce_module inattendu")
    if dest.is_symlink():
        raise ValueError("Dossier sce_module redirigé")
    blobs = {}
    with tarfile.open(archive, "r:*") as source:
        for name, meta in lock["members"].items():
            if Path(name).name != name or name not in ("libc.prx", "libSceFios2.prx"):
                raise ValueError("Nom inattendu")
            members = [x for x in source.getmembers() if x.name == meta["archive_path"]]
            if len(members) != 1 or not members[0].isfile() or members[0].size != meta["bytes"]:
                raise ValueError("Entrée runtime inattendue: " + name)
            with source.extractfile(members[0]) as stream:
                data = stream.read(meta["bytes"] + 1)
            if len(data) != meta["bytes"] or hashlib.sha256(data).hexdigest() != meta["sha256"]:
                raise ValueError("Empreinte runtime incorrecte: " + name)
            target = dest / name
            if (target.exists() or target.is_symlink()) and not exact_file(target, meta):
                raise ValueError("Refus d'écraser un module différent: " + name)
            blobs[name] = data
    dest.mkdir(exist_ok=True)
    for name, data in blobs.items():
        target = dest / name
        if not target.exists():
            with target.open("xb") as stream:
                stream.write(data)
    return check(stage, lock)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--private-lab", action="store_true", required=True,
                        help="Aucun droit de redistribution publique établi")
    args = parser.parse_args()
    lock = json.loads(LOCK.read_text())
    result = install(args.stage, args.archive, lock) if args.archive else check(args.stage, lock)
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
