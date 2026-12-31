#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare the verified inventories of two local PS4 Kit exports."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy

verify = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))["verify"]


def verified_manifest(root, *, strict=False):
    absolute = root.absolute()
    root = absolute.resolve(strict=True)
    if strict and root != absolute:
        raise ValueError("Racine SDK redirigée")
    manifest = root / "sdk-manifest.json"
    if manifest.is_symlink() or not manifest.is_file():
        raise ValueError("Missing or redirected SDK manifest")
    contents = manifest.read_bytes()
    record = verify(root)
    if record != json.loads(contents) or manifest.read_bytes() != contents:
        raise ValueError("SDK manifest changed during verification")
    return record, contents


def verified_record(root):
    record, raw = verified_manifest(root)
    return record, hashlib.sha256(raw).hexdigest()


def compare(reference, candidate):
    old, old_sha = verified_record(reference)
    new, new_sha = verified_record(candidate)
    old_files, new_files = old["files"], new["files"]
    shared = old_files.keys() & new_files.keys()
    changes = {}
    for path in sorted(shared):
        fields = sorted(k for k in old_files[path].keys() | new_files[path].keys()
                        if old_files[path].get(k) != new_files[path].get(k))
        if fields:
            changes[path] = fields
    missing = object()
    return {
        "reference_manifest_sha256": old_sha,
        "candidate_manifest_sha256": new_sha,
        "reference_commit": old.get("kit_commit"),
        "candidate_commit": new.get("kit_commit"),
        "added": sorted(new_files.keys() - old_files.keys()),
        "removed": sorted(old_files.keys() - new_files.keys()),
        "changed": changes,
        "metadata_changed": sorted(key for key in old.keys() | new.keys()
                                   if key != "files" and old.get(key, missing) != new.get(key, missing)),
        "unchanged_files": len(shared) - len(changes),
    }


def additive_proof(reference, candidate):
    old, old_raw = verified_manifest(reference, strict=True)
    new, new_raw = verified_manifest(candidate, strict=True)
    derive = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))["derive_delta"]
    return derive(old_raw, new_raw)


def provider_additions(reference, candidate, catalogue):
    _, old_raw = verified_manifest(reference, strict=True)
    _, new_raw = verified_manifest(candidate, strict=True)
    additive = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
    raw = additive["read_regular"](catalogue.absolute())
    return additive["extend_provider_rules"](old_raw, new_raw, json.loads(raw))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--additive-proof", action="store_true",
                      help="Émettre la preuve standard uniquement si la transition est additive")
    mode.add_argument("--provider-additions", type=Path, metavar="CATALOGUE",
                      help="Prolonger le catalogue attesté des fournisseurs sans le modifier")
    args = parser.parse_args()
    try:
        if args.provider_additions is not None:
            result = provider_additions(args.reference, args.candidate, args.provider_additions)
        elif args.additive_proof:
            result = additive_proof(args.reference, args.candidate)
        else:
            result = compare(args.reference, args.candidate)
        print(json.dumps(result, indent=2))
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"SDK comparison refused: {error}\n")
