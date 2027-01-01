#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester le libTIFF core ou riche exporté contre sa fermeture active."""
import argparse
import json
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
CLOSURE=runpy.run_path(str(ROOT/"toolchain/tiff-active-providers.py"))


def resolve(sdk,mode,prefix=None,rich=False):
    data=CLOSURE["resolve"](sdk,mode,rich=rich)
    family="libtiff-rich" if rich else "libtiff"
    core_lock=ROOT/"toolchain/libtiff-active-providers.json"
    lock=ROOT/"toolchain"/(family+"-active-providers.json")
    proof=json.loads((ROOT/"toolchain"/(family+"-active-artifacts.json")).read_text())
    if proof["schema_version"]!=1 or P["digest"](lock)!=proof["provider_lock_sha256"]:
        raise ValueError("Identité fermeture TIFF différente")
    if prefix is None:
        prefix=sdk.parent/("ps4-kit-"+family)/"active"/mode
    if not prefix.is_absolute() or prefix.resolve()!=prefix:
        raise ValueError("Préfixe TIFF non canonique")
    inv=P["verified_inventory"](prefix,{"share/libtiff-artifacts.sha256":proof["profiles"][mode]})
    if data.get("relink"):
        additive=runpy.run_path(str(ROOT/"toolchain/verify-sdk-additive.py"))
        verify=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))["verify"]
        additive["verify_provider_sdk"](sdk,data["sdk_manifest_sha256"],verify,
            ROOT/"toolchain/sdk-provider-additions.json",provider=prefix,package_manifest=proof["profiles"][mode])
    share=prefix/"share"
    if ((share/"libtiff-profile").read_text().strip()!=mode or
            (share/"libtiff-feature-profile").read_text().strip()!=("rich" if rich else "core") or
            (share/"libtiff-active-providers.json").read_bytes()!=core_lock.read_bytes() or
            (rich and (share/"libtiff-rich-active-providers.json").read_bytes()!=lock.read_bytes()) or
            (share/"libtiff.lock.json").read_bytes()!=(ROOT/"toolchain/libtiff.lock.json").read_bytes() or
            (share/"libtiff-providers.identity").read_text().splitlines()!=data["identity"]):
        raise ValueError("Identité du paquet TIFF différente")
    items=data["inputs"]+[str(prefix/name) for name in sorted(inv)]
    if any(any(c in value for c in ";\r\n") for value in (str(prefix),*items)):
        raise ValueError("Chemin TIFF ambigu")
    return {"prefix":str(prefix),"roots":data["roots"],"inputs":items}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    parser.add_argument("--prefix",type=Path)
    parser.add_argument("--rich",action="store_true")
    args=parser.parse_args()
    try:
        print(json.dumps(resolve(args.sdk,args.mode,args.prefix,args.rich)))
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"SDL2_image TIFF refusé : {error}\n")
