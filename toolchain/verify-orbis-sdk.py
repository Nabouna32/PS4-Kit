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


CAPABILITY_HEADER = "include/ps4-kit/capabilities.h"


def capabilities(files):
    if CAPABILITY_HEADER not in files:
        return None
    entries = {}
    for feature, header, library in (
        ("video_avc", "ps4-kit/videodec2.h", "Videodec2"),
        ("network", "orbis/Net.h", "Net"),
        ("audio_out", "orbis/AudioOut.h", "AudioOut"),
    ):
        interface = {"header": "include/" + header, "library": f"lib/libSce{library}.so"}
        if not all(path in files for path in interface.values()):
            raise ValueError(f"Incomplete capability: {feature}")
        entries[feature] = {**interface, "runtime": "unknown"}
    return {"version": 1, "features": entries}


def verify(root, *, expect_manifest_sha256=None, expect_kit_commit=None):
    manifest = root / "sdk-manifest.json"
    if manifest.is_symlink() or not manifest.is_file():
        raise ValueError("Missing or redirected SDK manifest")
    contents = manifest.read_bytes()
    if expect_manifest_sha256 is not None:
        expected = expected_hex(expect_manifest_sha256, 64, "SDK manifest SHA-256")
        if hashlib.sha256(contents).hexdigest() != expected:
            raise ValueError("Unexpected SDK manifest SHA-256")
    record = json.loads(contents)
    if record.get("schema_version") != 2 or record.get("name") != "PS4 Kit":
        raise ValueError("Expected PS4 Kit manifest v2")
    if {"profile", "stat_abi", "stat72_lock_sha256"}.intersection(record):
        raise ValueError("Obsolete SDK metadata")
    expected_hex(record.get("headers_lock_sha256", ""), 64, "headers lock")
    if expect_kit_commit is not None:
        expected = expected_hex(expect_kit_commit, 40, "kit commit")
        if record.get("kit_commit") != expected:
            raise ValueError("Unexpected kit commit")
    if record["files"] != inventory(root):
        raise ValueError("SDK file inventory or contents changed")
    expected_caps = capabilities(record["files"])
    if expected_caps is None:
        if "capabilities" in record:
            raise ValueError("Unexpected capabilities without API")
    elif record.get("capabilities") != expected_caps:
        raise ValueError("Inconsistent SDK capabilities")
    if manifest.is_symlink() or manifest.read_bytes() != contents:
        raise ValueError("SDK manifest changed during verification")
    return record


def add_pin_options(parser):
    parser.add_argument("--expect-manifest-sha256", help="Require the SHA-256 of the entire manifest")
    parser.add_argument("--expect-kit-commit", help="Require the full 40-digit SDK commit")


def pin_options(args):
    return dict(expect_manifest_sha256=args.expect_manifest_sha256,
                expect_kit_commit=args.expect_kit_commit)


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
