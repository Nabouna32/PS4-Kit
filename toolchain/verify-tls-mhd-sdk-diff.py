#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation bornée : uniquement les deux exports SDK épinglés."""
import hashlib
import json
from pathlib import Path
import sys
from importlib.util import module_from_spec, spec_from_file_location

toolchain = Path(__file__).resolve().parent
spec = spec_from_file_location("verify_orbis_sdk", toolchain / "verify-orbis-sdk.py")
verifier = module_from_spec(spec)
spec.loader.exec_module(verifier)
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
    "removed_path_sha256": sorted(hashlib.sha256(k.encode()).hexdigest() for k in old.keys() - new.keys()),
}
for key, paths in actual.items():
    if paths != sorted(lock[key]):
        raise SystemExit(f"Différence SDK non attestée : {key}: {paths}")
    print(f"{key}: {', '.join(paths)}")
