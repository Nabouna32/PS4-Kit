#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation bornée du delta d'export AVC et des paquets exacts, sans retag."""
import hashlib
import json
from pathlib import Path
import runpy
from historical_provider_layout import verify_manifest
import sys

toolchain = Path(__file__).resolve().parent
if len(sys.argv) != 4:
    raise SystemExit("Usage: verify-avc-sdk-compatibility.py OLD_SDK NEW_SDK PACKAGES_ROOT")
old, new, root = (Path(arg).resolve(strict=True) for arg in sys.argv[1:])
lock = json.loads((toolchain / "avc-sdk-compatibility.json").read_text())
previous_path = toolchain / "wchar-sdk-compatibility.json"

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

if lock["schema_version"] != 1 or digest(previous_path) != lock["previous_qualification_sha256"]:
    raise SystemExit("Qualification historique différente")
previous = json.loads(previous_path.read_text())
compare = runpy.run_path(str(toolchain / "diff-orbis-sdk.py"))["compare"]
actual = compare(old, new)
if actual != lock["comparison"]:
    raise SystemExit(f"Delta SDK non attesté : {actual}")
if previous["qualified_sdk"] != {
    "commit": actual["reference_commit"],
    "manifest_sha256": actual["reference_manifest_sha256"],
}:
    raise SystemExit("Référence historique différente")
if actual["added"] != ["include/ps4-kit/avc_session.hpp"] or actual["removed"] or actual["changed"]:
    raise SystemExit("Delta SDK non additif")
packages = previous["packages"]
additional = lock["additional_packages"]
if packages.keys() & additional.keys():
    raise SystemExit("Manifeste dupliqué")
for relative, expected in (packages | additional).items():
    verify_manifest(root, relative, expected)
print(f"Delta AVC exact : {actual['unchanged_files']} fichiers inchangés, un en-tête ajouté")
print(f"{len(packages)} manifestes hérités + {len(additional)} additionnels et leurs fichiers intègres")
