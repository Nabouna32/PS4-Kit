#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester seulement l'ABI appel-only historique de libffi."""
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
        raise ValueError("SDK ou profil libffi invalide")
    proof=json.loads((ROOT/"toolchain/libffi-active.lock.json").read_text())
    if (proof["schema_version"]!=1 or proof["version"]!="3.8.3" or proof["capability"]!="call-only"
            or P["digest"](ROOT/"toolchain/libffi-3.8.3-orbis-call-only.patch")!=proof["patch_sha256"]):
        raise ValueError("Contrat libffi différent")
    ADDITIVE["verify_provider_sdk"](sdk, proof["consumer_sdk_manifest_sha256"], SDK["verify"],
        ROOT/"toolchain/sdk-provider-additions.json",
        provider=prefix or sdk.parent/"ps4-kit-libffi/active"/mode, package_manifest=proof["profiles"][mode])
    family=sdk.parent/"ps4-kit-libffi"
    active=family/"active"/mode
    if prefix is None:
        prefix=active
    elif prefix not in (active,family/proof["source_revision"]/mode):
        raise ValueError("Préfixe libffi étranger")
    files=P["verified_inventory"](prefix,{"share/libffi-artifacts.sha256":proof["profiles"][mode]})
    required={"include/ffi.h","include/ffitarget.h","lib/libffi.a",
              "lib/pkgconfig/libffi.pc","lib/cmake/libffi/libffi-config.cmake",
              "share/libffi-profile","share/libffi-capability",
              "share/libffi-source.sha256","share/libffi-3.8.3-orbis-call-only.patch",
              "share/licenses/libffi-LICENSE"}
    if (not required<=files.keys()
            or files["share/libffi-source.sha256"]!=proof["source_notice_sha256"]
            or files["share/libffi-3.8.3-orbis-call-only.patch"]!=proof["patch_sha256"]
            or files["share/licenses/libffi-LICENSE"]!=proof["license_sha256"]
            or (prefix/"share/libffi-profile").read_text().strip()!=mode
            or (prefix/"share/libffi-capability").read_text().strip()!="call-only"
            or "#define FFI_CLOSURES 0" not in (prefix/"include/ffitarget.h").read_text().splitlines()):
        raise ValueError("Paquet libffi appel-only incomplet ou modifié")
    with (prefix/"lib/libffi.a").open("rb") as stream:
        if stream.read(8)!=b"!<arch>\n":
            raise ValueError("Archive libffi invalide")
    return {"prefix":str(prefix),"version":proof["version"],"capability":"call-only"}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    parser.add_argument("prefix",type=Path)
    args=parser.parse_args()
    print(json.dumps(resolve(args.sdk,args.mode,args.prefix)))
