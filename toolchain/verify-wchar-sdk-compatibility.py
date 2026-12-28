#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation bornée des exports et paquets intacts, sans retag."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from importlib.util import module_from_spec, spec_from_file_location

toolchain = Path(__file__).resolve().parent
spec = spec_from_file_location("verify_orbis_sdk", toolchain / "verify-orbis-sdk.py")
verifier = module_from_spec(spec)
spec.loader.exec_module(verifier)
lock = json.loads((toolchain / "wchar-sdk-compatibility.json").read_text())
if len(sys.argv) != 4:
    raise SystemExit("Usage: verify-wchar-sdk-compatibility.py OLD_SDK NEW_SDK PACKAGES_ROOT")
records = []
for path, name in zip(sys.argv[1:3], ("previous_sdk", "qualified_sdk"), strict=True):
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
root = Path(sys.argv[3]).resolve(strict=True)
for path, expected in lock["packages"].items():
    manifest = root / path
    if hashlib.sha256(manifest.read_bytes()).hexdigest() != expected:
        raise SystemExit(f"Manifeste non attesté : {path}")
    prefix = manifest.parent.parent if manifest.parent.name == "share" else manifest.parent
    subprocess.run(["sha256sum", "--quiet", "-c", str(manifest)], cwd=prefix, check=True)
print(f"{len(lock['packages'])} manifestes et leurs fichiers intègres")
