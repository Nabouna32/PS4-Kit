#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check the exact local SDK inventory (not a signature or release approval)."""
import argparse
import hashlib
import json
from pathlib import Path


def inventory(root):
    result = {}
    for p in sorted(root.rglob("*")):
        if p.is_symlink():
            raise ValueError(f"Export contains symlink: {p}")
        if p == root / "sdk-manifest.json":
            continue
        if p.is_file():
            with p.open("rb") as stream:
                sha = hashlib.file_digest(stream, "sha256").hexdigest()
            result[p.relative_to(root).as_posix()] = {
                "sha256": sha, "executable": bool(p.stat().st_mode & 0o111)}
        elif not p.is_dir():
            raise ValueError(f"Unexpected file: {p}")
    return result


def verify(root):
    manifest = root / "sdk-manifest.json"
    if manifest.is_symlink() or not manifest.is_file():
        raise ValueError("Missing or redirected SDK manifest")
    record = json.loads(manifest.read_text())
    if record["schema_version"] != 1 or record["profile"] != "orbis-llvm22-native":
        raise ValueError("Wrong SDK profile")
    if record["files"] != inventory(root):
        raise ValueError("SDK file inventory or contents changed")
    return record


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    try:
        record = verify(args.output.resolve())
        print(f"SDK verified: {len(record['files'])} files")
    except (OSError, KeyError, ValueError) as error:
        parser.exit(1, f"SDK verification failed: {error}\n")
