#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check the exact local SDK inventory (not a signature or release approval)."""
import argparse
import hashlib
import json
import re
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


def expected_hex(text, digits, label):
    if not re.fullmatch(r"[a-fA-F0-9]{%d}" % digits, text):
        raise ValueError(f"Invalid expected {label}")
    return text.lower()


def verify(root, *, expect_manifest_sha256=None, expect_kit_commit=None, expect_stat_abi=None):
    manifest = root / "sdk-manifest.json"
    if manifest.is_symlink() or not manifest.is_file():
        raise ValueError("Missing or redirected SDK manifest")
    contents = manifest.read_bytes()
    if expect_manifest_sha256 is not None:
        expected = expected_hex(expect_manifest_sha256, 64, "SDK manifest SHA-256")
        if hashlib.sha256(contents).hexdigest() != expected:
            raise ValueError("Unexpected SDK manifest SHA-256")
    record = json.loads(contents)
    if record["schema_version"] != 1 or record["profile"] != "orbis-llvm22-native":
        raise ValueError("Wrong SDK profile")
    if expect_kit_commit is not None:
        expected = expected_hex(expect_kit_commit, 40, "kit commit")
        if record.get("kit_commit") != expected:
            raise ValueError("Unexpected kit commit")
    if expect_stat_abi is not None:
        if expect_stat_abi not in ("native", "orbis-stat72"):
            raise ValueError("Invalid expected stat ABI")
        wanted_abi = None if expect_stat_abi == "native" else expect_stat_abi
        if record.get("stat_abi") != wanted_abi:
            raise ValueError("Unexpected stat ABI")
    if record["files"] != inventory(root):
        raise ValueError("SDK file inventory or contents changed")
    if manifest.is_symlink() or manifest.read_bytes() != contents:
        raise ValueError("SDK manifest changed during verification")
    return record


def add_pin_options(parser):
    parser.add_argument("--expect-manifest-sha256", help="Require the SHA-256 of the entire manifest")
    parser.add_argument("--expect-kit-commit", help="Require the full 40-digit SDK commit")
    parser.add_argument("--expect-stat-abi", choices=("native", "orbis-stat72"),
                        help="Require the expected stat layout")


def pin_options(args):
    return dict(expect_manifest_sha256=args.expect_manifest_sha256,
                expect_kit_commit=args.expect_kit_commit, expect_stat_abi=args.expect_stat_abi)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1])
    add_pin_options(parser)
    args = parser.parse_args()
    try:
        record = verify(args.output.resolve(), **pin_options(args))
        print(f"SDK verified: {len(record['files'])} files")
    except (OSError, KeyError, ValueError) as error:
        parser.exit(1, f"SDK verification failed: {error}\n")
