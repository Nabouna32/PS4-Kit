#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation bornée : uniquement les deux exports SDK épinglés."""
import json
from pathlib import Path
import sys
from importlib.machinery import SourceFileLoader

toolchain = Path(__file__).resolve().parent
verifier = SourceFileLoader("verify_orbis_sdk", str(toolchain / "verify-orbis-sdk.py")).load_module()
lock = json.loads((toolchain / "tls-mhd-sdk-compatibility.json").read_text())
records = []
for path, name in zip(sys.argv[1:], ("previous_sdk", "qualified_sdk"), strict=True):
    expected = lock[name]
    records.append(verifier.verify(Path(path).resolve(strict=True),
        expect_manifest_sha256=expected["manifest_sha256"], expect_kit_commit=expected["commit"]))
old, new = (record["files"] for record in records)
actual = {
    "changed": sorted(k for k in old.keys() & new.keys() if old[k] != new[k]),
    "added": sorted(new.keys() - old.keys()),
    "removed": sorted(old.keys() - new.keys()),
}
for key, paths in actual.items():
    if paths != sorted(lock[key]):
        raise SystemExit(f"Différence SDK non attestée : {key}: {paths}")
    print(f"{key}: {', '.join(paths)}")
