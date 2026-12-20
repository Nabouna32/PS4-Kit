#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Fail early if a committed Mesa export proof no longer matches its input locks."""
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
native_lock = ROOT / "gpu/orbis-mesa-native.lock.json"
stat72_lock = ROOT / "toolchain/orbis-stat72.lock.json"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check():
    mesa_tree = json.loads(native_lock.read_bytes())["patched_tree"]
    shared = {"native_lock_sha256": digest(native_lock), "mesa_tree": mesa_tree}
    errors = []
    for profile in ("native", "stat72"):
        path = ROOT / "docs/evidence" / f"orbis-mesa-{profile}.json"
        proof = json.loads(path.read_bytes())
        expected = dict(shared)
        if profile == "stat72":
            expected["stat72_lock_sha256"] = digest(stat72_lock)
        for key, value in expected.items():
            if proof.get(key) != value:
                errors.append(f"{path.relative_to(ROOT)}: {key} périmé ; requalifier {profile}")
    return errors


if __name__ == "__main__":
    try:
        problems = check()
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"Preuves Mesa illisibles : {error}")
    if problems:
        sys.exit("\n".join(problems))
    print("Preuves Mesa native et stat72 conformes aux verrous.")
