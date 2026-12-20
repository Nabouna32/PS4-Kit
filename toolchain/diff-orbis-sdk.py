#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare the verified inventories of two local PS4 Kit exports."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy

verify = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))["verify"]


def verified_record(root):
    root = root.resolve(strict=True)
    manifest = root / "sdk-manifest.json"
    if manifest.is_symlink() or not manifest.is_file():
        raise ValueError("Missing or redirected SDK manifest")
    contents = manifest.read_bytes()
    record = verify(root)
    if record != json.loads(contents) or manifest.read_bytes() != contents:
        raise ValueError("SDK manifest changed during verification")
    return record, hashlib.sha256(contents).hexdigest()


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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(compare(args.reference, args.candidate), indent=2))
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"SDK comparison refused: {error}\n")
