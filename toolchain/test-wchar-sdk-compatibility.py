#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les fournisseurs intacts avec le SDK aux limites wchar corrigées."""
import json
from pathlib import Path
import subprocess
import sys

toolchain = Path(__file__).resolve().parent
if len(sys.argv) not in (5,6) or (len(sys.argv)==6 and sys.argv[5] != "--archives-only"):
    raise SystemExit("Usage: test-wchar-sdk-compatibility.py OLD_SDK NEW_SDK PACKAGES_ROOT CREATE_FSELF [--archives-only]")
old, sdk, root, fself = (Path(arg).resolve(strict=True) for arg in sys.argv[1:5])
subprocess.run([sys.executable, "-B", str(toolchain / "verify-wchar-sdk-compatibility.py"),
                str(old), str(sdk), str(root)], check=True)
lock = json.loads((toolchain / "wchar-sdk-compatibility.json").read_text())
from historical_sdk_providers import run

run(root, sdk, fself, lock["packages"], ("debug", "release"), archives_only=len(sys.argv) == 6)
print("Archives intactes : reliaisons Debug et Release PASS" if len(sys.argv) == 6
      else "Fournisseurs intacts : reliaisons Debug et Release PASS")
