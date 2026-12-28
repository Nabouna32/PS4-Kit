#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les fournisseurs historiques exacts sur le SDK additif AVC attesté."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from historical_sdk_providers import run

toolchain = Path(__file__).resolve().parent
if len(sys.argv) != 7 or sys.argv[5] not in ("debug", "release"):
    raise SystemExit("Usage: test-avc-historical-compatibility.py OLD_SDK NEW_SDK PACKAGES_ROOT CREATE_FSELF MODE GENISOIMAGE")
old, sdk, root, fself = (Path(arg).resolve(strict=True) for arg in sys.argv[1:5])
mode = sys.argv[5]
geniso = Path(sys.argv[6]).resolve(strict=True)
subprocess.run([sys.executable, "-B", str(toolchain / "verify-avc-sdk-compatibility.py"),
                str(old), str(sdk), str(root)], check=True)
prior = json.loads((toolchain / "wchar-sdk-compatibility.json").read_text())["packages"]
extra = json.loads((toolchain / "avc-sdk-compatibility.json").read_text())["additional_packages"]
with tempfile.TemporaryDirectory() as tmp:
    fixture = Path(tmp) / "fixture"
    subprocess.run(["bash", str(toolchain / "make-test-libcdio-fixture.sh"),
                    str(geniso), str(fixture), "stat-copy"], check=True)
    run(root, sdk, fself, prior | extra, (mode,), cdio_image=fixture / "kit.iso")
print(f"Fournisseurs historiques exacts : reliaisons AVC {mode} PASS")
