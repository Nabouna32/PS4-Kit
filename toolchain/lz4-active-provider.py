#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester le paquet LZ4 actif et sa liaison avec le SDK qualifié."""
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def resolve(sdk, mode):
    if mode not in ("debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil LZ4 invalide")
    proof = json.loads((ROOT/"toolchain/lz4-active-providers.json").read_text())
    lock = ROOT/"toolchain/lz4.lock.json"
    if (proof["schema_version"] != 1 or proof["source_lock_sha256"] != P["digest"](lock)
            or proof["version"] != json.loads(lock.read_text())["version"]):
        raise ValueError("Identité LZ4 différente")
    ADDITIVE["verify_provider_sdk"](sdk, proof["sdk_manifest_sha256"], SDK["verify"],
        ROOT/"toolchain/sdk-provider-additions.json",
        provider=sdk.parent/"ps4-kit-lz4/active"/mode, package_manifest=proof["profiles"][mode])
    prefix = sdk.parent/"ps4-kit-lz4/active"/mode
    inventory = P["verified_inventory"](prefix, {"share/lz4-artifacts.sha256": proof["profiles"][mode]})
    required = {"include/lz4.h", "include/lz4hc.h", "include/lz4frame.h", "lib/liblz4.a",
                "lib/cmake/lz4/lz4Config.cmake", "lib/pkgconfig/liblz4.pc", "share/lz4-profile"}
    if (not required <= inventory.keys() or inventory.get("share/lz4.lock.json") != proof["source_lock_sha256"]
            or (prefix/"share/lz4-profile").read_text().strip() != mode):
        raise ValueError("Paquet LZ4 incomplet ou profil différent")
    with (prefix/"lib/liblz4.a").open("rb") as stream:
        if stream.read(8) != b"!<arch>\n":
            raise ValueError("Archive LZ4 invalide")
    return {"version": proof["version"], "prefix": str(prefix)}
