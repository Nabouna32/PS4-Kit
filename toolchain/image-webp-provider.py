#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester WebP 1.6.0 existant pour SDL2_image sans compiler un doublon."""
import argparse
import json
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def resolve(sdk,mode,prefix=None):
    if mode not in ("debug","release") or not sdk.is_absolute() or sdk.resolve()!=sdk:
        raise ValueError("SDK ou profil WebP invalide")
    proof=json.loads((ROOT/"toolchain/webp-consumption.lock.json").read_text())
    if proof["schema_version"]!=1:
        raise ValueError("Preuve WebP invalide")
    if prefix is None:
        prefix=sdk.parent/"ps4-kit-libwebp/active"/mode
    if not prefix.is_absolute() or prefix.resolve()!=prefix:
        raise ValueError("Préfixe WebP non canonique")
    history=json.loads((ROOT/"toolchain/avc-sdk-compatibility.json").read_text())["additional_packages"]
    path="share/libwebp-artifacts.sha256"
    key=f"ps4-kit-libwebp/{proof['historical_revision']}/{mode}/{path}"
    inv=P["verified_inventory"](prefix,{path:history[key]})
    ADDITIVE["verify_provider_sdk"](sdk, proof["consumer_sdk_manifest_sha256"], SDK["verify"],
        ROOT/"toolchain/sdk-provider-additions.json", provider=prefix, package_manifest=history[key])
    if ((prefix/"share/libwebp-profile").read_text().strip()!=mode or
            (prefix/"share/libwebp.lock.json").read_bytes()!=(ROOT/"toolchain/libwebp.lock.json").read_bytes()):
        raise ValueError("Identité WebP différente")
    items=[str(prefix/name) for name in sorted(inv)]
    if any(any(c in value for c in ";\r\n") for value in (str(prefix),*items)):
        raise ValueError("Chemin WebP ambigu")
    return {"prefix":str(prefix),"inputs":items}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    parser.add_argument("--prefix",type=Path)
    args=parser.parse_args()
    try:
        print(json.dumps(resolve(args.sdk,args.mode,args.prefix)))
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"SDL2_image WebP refusé : {error}\n")
