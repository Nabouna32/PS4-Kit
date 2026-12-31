#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les fournisseurs de compression du profil riche libzip."""
import argparse
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
CONTRACT = {
    "bzip2": ("bzip2", "libbz2.a", "bzip2.pc", "1.0.8"),
    "liblzma": ("xz", "liblzma.a", "liblzma.pc", "5.8.5"),
    "zstd": ("zstd", "libzstd.a", "libzstd.pc", "1.6.0"),
}


def resolve(sdk, mode, lock=None):
    if mode not in ("host", "debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil libzip invalide")
    if lock is None:
        lock = json.loads((ROOT / "toolchain/libzip.lock.json").read_text())
    entries = lock["rich_codecs"]["providers"][mode]
    if set(entries) != set(CONTRACT):
        raise ValueError("Fermeture de compression libzip incomplète")
    roots, inputs = {}, []
    for family, (name, archive, module, version) in CONTRACT.items():
        data = entries[family]
        path = Path(data["root"])
        expected = Path("ps4-kit-" + family) / "active" / mode
        if mode == "host" and family == "liblzma":
            expected = Path("ps4-kit-" + family) / data["sha256"] / mode
        manifest = "share/" + name + "-artifacts.sha256"
        if path != expected or data["manifest"] != manifest or data["version"] != version:
            raise ValueError("Fournisseur de compression étranger : " + family)
        root = sdk.parent / path
        files = P["verified_inventory"](root, {manifest: data["sha256"]})
        pc = "lib/pkgconfig/" + module
        if not {"lib/" + archive, pc} <= files.keys():
            raise ValueError("Fournisseur de compression incomplet : " + family)
        lines = (root / pc).read_text().splitlines()
        versions = [line.partition(":")[2].strip() for line in lines if line.startswith("Version:")]
        if versions != [version]:
            raise ValueError("Version de compression différente : " + family)
        roots[family] = str(root)
        inputs.extend(str(root / relative) for relative in files)
    return {"roots": roots, "inputs": inputs}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    args = parser.parse_args()
    print(json.dumps(resolve(args.sdk, args.mode), sort_keys=True))
