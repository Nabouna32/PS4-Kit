#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Sélection attestée du profil AVIF lecture seule pour SDL2_image."""
import argparse
import json
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
VERIFY=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
LOCK=ROOT/"toolchain/libavif.lock.json"
CONSUMPTION=ROOT/"toolchain/avif-decode-consumption.lock.json"


def resolve(sdk,mode,prefix=None):
    if mode not in ("debug","release") or not sdk.is_absolute() or sdk.resolve()!=sdk:
        raise ValueError("SDK ou profil AVIF invalide")
    proof=json.loads(CONSUMPTION.read_text())
    lock=json.loads(LOCK.read_text())
    if (proof["schema_version"]!=1 or
        lock["sdk_manifest_sha256"]!=proof["source_sdk_manifest_sha256"]):
        raise ValueError("Provenance de fabrication AVIF différente")
    ADDITIVE["verify_provider_sdk"](sdk, proof["consumer_sdk_manifest_sha256"], VERIFY["verify"],
        ROOT/"toolchain/sdk-provider-additions.json",
        provider=prefix or sdk.parent/"ps4-kit-libavif-decode/active"/mode, package_manifest=proof["profiles"][mode])
    if prefix is None:
        prefix=sdk.parent/"ps4-kit-libavif-decode/active"/mode
    dav=sdk.parent/"ps4-kit-dav1d/active"/mode
    inputs=[]
    for root,name,expected in ((prefix,"libavif",proof["profiles"][mode]),
                               (dav,"dav1d",lock["providers"][mode]["dav1d"])):
        if not root.is_absolute() or root.resolve()!=root:
            raise ValueError("Préfixe AVIF non canonique : "+str(root))
        relative="share/"+name+"-artifacts.sha256"
        inv=P["verified_inventory"](root,{relative:expected})
        if (root/"share"/(name+"-profile")).read_text().strip()!=mode:
            raise ValueError("Profil AVIF/dav1d différent")
        inputs.extend(str(root/name) for name in sorted(inv))
    if ((prefix/"share/libavif.lock.json").read_bytes()!=LOCK.read_bytes() or
        (prefix/"share/libavif-feature-profile").read_text().strip()!="decode" or
        (prefix/"share/libavif-dependencies.sha256").read_text().splitlines()!=
        [lock["providers"][mode]["dav1d"]+"  dav1d"]):
        raise ValueError("Fermeture de lecture AVIF différente")
    if any(any(c in value for c in ";\r\n") for value in (str(prefix),str(dav),*inputs)):
        raise ValueError("Chemin CMake AVIF ambigu")
    return {"avif":str(prefix),"dav1d":str(dav),"inputs":inputs}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    parser.add_argument("--prefix",type=Path)
    args=parser.parse_args()
    try:
        print(json.dumps(resolve(args.sdk,args.mode,args.prefix)))
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"SDL2_image AVIF refusé : {error}\n")
