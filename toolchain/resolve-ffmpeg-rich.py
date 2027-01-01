#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les racines explicites du profil FFmpeg riche, sans substitution."""
import argparse
import json
from pathlib import Path
import re
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))
ADDITIVE = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def resolve_roots(mode, sdk, roots, lock_path, *, compatible=False, provider=None, package_manifest=None):
    sdk = sdk.absolute()
    if sdk.resolve() != sdk:
        raise ValueError("SDK FFmpeg redirigé")
    lock = json.loads(lock_path.read_text())
    identity = lock["sdk_manifest_sha256"]
    if (lock["schema_version"] != 1 or lock["profile"] != "rich" or
            mode not in lock["providers"]):
        raise ValueError("Profil SDK FFmpeg riche différent")
    actual = P["digest"](sdk / "sdk-manifest.json")
    if compatible:
        ADDITIVE["verify_provider_sdk"](sdk, identity, SDK["verify"],
                                        ROOT / "toolchain/sdk-provider-additions.json", provider=provider,
                                        package_manifest=package_manifest)
    else:
        SDK["verify"](sdk, expect_manifest_sha256=identity)
    expected = lock["providers"][mode]
    if roots.keys() != expected.keys():
        raise ValueError("Ensemble de fournisseurs FFmpeg riche différent")
    result, inputs = {}, []
    for name, path in sorted(roots.items()):
        p = Path(path)
        if not p.is_absolute() or p.resolve(strict=True) != p or not re.fullmatch(r"/[A-Za-z0-9._/-]+", str(p)):
            raise ValueError(f"Chemin de fournisseur incompatible : {name}")
        if name == "zlib" and mode != "host":
            if p != sdk or expected[name] != identity:
                raise ValueError("zlib cible doit être celle du SDK exact")
        else:
            rel = f"share/{name}-artifacts.sha256"
            inventory = P["verified_inventory"](p, {rel: expected[name]})
            inputs.extend(str(p / f) for f in inventory)
        result[name] = p
    if P["digest"](sdk / "sdk-manifest.json") != actual:
        raise ValueError("SDK FFmpeg modifié pendant la qualification")
    return result, inputs


def resolve(mode, sdk, spec, lock_path):
    return resolve_roots(mode, sdk, json.loads(spec.read_text()), lock_path)[0]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    parser.add_argument("sdk", type=Path)
    parser.add_argument("spec", type=Path)
    args = parser.parse_args()
    lock = Path(__file__).with_name("ffmpeg-rich.lock.json" if args.mode == "host"
                                    else "ffmpeg-rich-target.lock.json")
    try:
        for name, path in resolve(args.mode, args.sdk, args.spec, lock).items():
            print(name, path)
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"Fermeture FFmpeg riche refusée : {error}\n")
