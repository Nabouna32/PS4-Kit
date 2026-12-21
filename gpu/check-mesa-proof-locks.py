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
    expected = {"native_lock_sha256": digest(native_lock), "mesa_tree": mesa_tree,
                "stat72_lock_sha256": digest(stat72_lock)}
    path = ROOT / "docs/evidence/orbis-mesa-stat72.json"
    proof = json.loads(path.read_bytes())
    errors = [f"{path.relative_to(ROOT)} : champ périmé {key}"
              for key, value in expected.items() if proof.get(key) != value]
    # La preuve antérieure reste une archive, sans reconstruction du profil retiré.
    historical = ROOT / "docs/evidence/orbis-mesa-native.json"
    if digest(historical) != "d0889f509bb6f5c7abecd9e63501fc0487de7314afd6ad37e0c65f2db0859669":
        errors.append("La preuve historique Mesa a changé")
    return errors


if __name__ == "__main__":
    try:
        problems = check()
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"Preuves Mesa illisibles : {error}")
    if problems:
        sys.exit("\n".join(problems))
    print("Preuve Mesa conforme aux verrous et archive historique intacte.")
