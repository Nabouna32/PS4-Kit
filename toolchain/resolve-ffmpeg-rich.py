#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les racines explicites du profil FFmpeg riche, sans substitution."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))


def resolve(mode, sdk, spec, lock_path):
    sdk = sdk.absolute()
    if sdk.resolve() != sdk:
        raise ValueError("SDK FFmpeg redirigé")
    lock = json.loads(lock_path.read_text())
    identity = lock["sdk_manifest_sha256"]
    if (lock["schema_version"] != 1 or lock["profile"] != "rich" or
            mode not in lock["providers"]):
        raise ValueError("Profil SDK FFmpeg riche différent")
    SDK["verify"](sdk, expect_manifest_sha256=identity)
    roots = json.loads(spec.read_text())
    expected = lock["providers"][mode]
    if roots.keys() != expected.keys():
        raise ValueError("Ensemble de fournisseurs FFmpeg riche différent")
    result = {}
    for name, path in sorted(roots.items()):
        p = Path(path)
        if not p.is_absolute() or p.resolve(strict=True) != p or not re.fullmatch(r"/[A-Za-z0-9._/-]+", str(p)):
            raise ValueError(f"Chemin de fournisseur incompatible : {name}")
        if name == "zlib" and mode != "host":
            if p != sdk or expected[name] != identity:
                raise ValueError("zlib cible doit être celle du SDK exact")
        else:
            rel = f"share/{name}-artifacts.sha256"
            P["verified_inventory"](p, {rel: expected[name]})
        result[name] = p
    if hashlib.sha256((sdk / "sdk-manifest.json").read_bytes()).hexdigest() != identity:
        raise ValueError("SDK FFmpeg modifié pendant la qualification")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    parser.add_argument("sdk", type=Path)
    parser.add_argument("spec", type=Path)
    parser.add_argument("--target-candidate", action="store_true",
                        help="Contrat cible en cours de qualification, aucune promotion")
    args = parser.parse_args()
    lock = Path(__file__).with_name("ffmpeg-rich-target.lock.json" if args.target_candidate
                                    else "ffmpeg-rich.lock.json")
    try:
        for name, path in resolve(args.mode, args.sdk, args.spec, lock).items():
            print(name, path)
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"Fermeture FFmpeg riche refusée : {error}\n")
