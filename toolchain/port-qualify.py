#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier un fournisseur facultatif avec les recettes et le garde existants."""
import argparse
import os
import runpy
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
PROVIDERS = ("json-c", "libconfig", "libsamplerate", "libyaml", "xxhash", "highway", "libyuv", "qrcodegen", "utf8proc", "libcbor")


def command(provider, sdk, archive, output):
    if provider not in PROVIDERS:
        raise ValueError("Fournisseur inconnu")
    return [sys.executable, "-B", str(ROOT / "scripts/disk_guard.py"),
            "--kit-build", "--dest", str(output.parent),
            "--peak-bytes", "1000000000", "--", sys.executable, "-B",
            str(ROOT / "toolchain" / f"qualify-{provider}.py"),
            str(sdk), str(archive), str(output)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("component", choices=PROVIDERS)
    parser.add_argument("--sdk", required=True, type=Path)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path,
                        help="Nouveau candidat D/R hors SDK, jamais promu automatiquement")
    args = parser.parse_args()
    validate = runpy.run_path(str(ROOT / "toolchain/qualify-static-provider.py"))["validate_paths"]
    try:
        sdk, archive, output = validate(args.sdk, args.archive, args.output)
    except ValueError as error:
        parser.error(str(error))
    invocation = command(args.component, sdk, archive, output)
    os.execv(invocation[0], invocation)


if __name__ == "__main__":
    main()
