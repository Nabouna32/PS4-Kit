#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier Libevent H/D/R et produire un candidat unique hors SDK."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "toolchain"


def qualify(sdk, archive, output):
    validate = runpy.run_path(str(TOOLS / "qualify-static-provider.py"))["validate_paths"]
    sdk, archive, output = validate(sdk, archive, output)
    with tempfile.TemporaryDirectory(prefix="libevent-qualification-", dir=output.parent) as temp:
        work = Path(temp)
        candidate = work / "candidate"
        candidate.mkdir()
        for mode in ("host", "debug", "release"):
            stage = work / mode
            subprocess.run(["bash", TOOLS / "build-libevent.sh", mode, sdk, archive, stage],
                           cwd=ROOT, check=True)
            prefix = candidate / mode
            os.rename(stage / "prefix", prefix)
            subprocess.run(["bash", TOOLS / "test-libevent.sh", mode, sdk, prefix],
                           cwd=ROOT, check=True)
            manifest = prefix / "share/libevent-artifacts.sha256"
            print(mode, "manifest", hashlib.sha256(manifest.read_bytes()).hexdigest(), flush=True)
        if output.exists() or output.is_symlink():
            raise ValueError("Sortie apparue pendant la qualification")
        os.rename(candidate, output)
    print("Candidat H/D/R qualifié en logiciel, sans exécution cible :", output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        qualify(args.sdk, args.archive, args.output)
    except ValueError as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
