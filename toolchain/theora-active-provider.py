#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester la fermeture Theora et Ogg avant consommation."""
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))
ADDITIVE = runpy.run_path(str(ROOT / "toolchain/verify-sdk-additive.py"))


def resolve(sdk, mode, prefix=None):
    if mode not in ("host", "debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil Theora invalide")
    path = ROOT / "toolchain/libtheora.lock.json"
    lock = json.loads(path.read_text())
    proof = json.loads((ROOT / "toolchain/libtheora-active.lock.json").read_text())
    if (proof["schema_version"] != 1 or proof["version"] != lock["version"]
            or P["digest"](path) != proof["source_lock_sha256"]):
        raise ValueError("Source Theora différente")
    ADDITIVE["verify_provider_sdk"](sdk, lock["sdk_manifest_sha256"], SDK["verify"],
                                    ROOT / "toolchain/sdk-provider-additions.json",
        provider=prefix or sdk.parent/"ps4-kit-libtheora/active"/mode, package_manifest=proof["profiles"][mode])
    family = sdk.parent / "ps4-kit-libtheora"
    active = family / "active" / mode
    if prefix is None:
        prefix = active
    elif prefix not in (active, family / "candidate" / mode):
        raise ValueError("Préfixe Theora étranger")
    ogg = sdk.parent / "ps4-kit-xiph/active" / mode / "ogg"
    files = P["verified_inventory"](prefix, {"share/libtheora-artifacts.sha256": proof["profiles"][mode]})
    ogg_files = P["verified_inventory"](ogg, {"share/ogg-artifacts.sha256": lock["ogg_manifest_sha256"][mode]})
    required = {"include/theora/theora.h", "include/theora/theoraenc.h", "include/theora/theoradec.h",
                "lib/libtheora.a", "lib/libtheoraenc.a", "lib/libtheoradec.a",
                "lib/pkgconfig/theora.pc", "lib/pkgconfig/theoraenc.pc", "lib/pkgconfig/theoradec.pc",
                "lib/cmake/Theora/TheoraConfig.cmake", "share/libtheora.lock.json",
                "share/libtheora-ogg.identity", "share/sdk-manifest.sha256",
                "share/libtheora-profile", "share/licenses/libtheora/COPYING"}
    if (not required <= files.keys() or files["share/libtheora.lock.json"] != proof["source_lock_sha256"]
            or files["share/licenses/libtheora/COPYING"] != lock["license_sha256"]
            or (prefix / "share/libtheora-profile").read_text().strip() != mode
            or (prefix / "share/sdk-manifest.sha256").read_text().strip() != lock["sdk_manifest_sha256"]
            or (prefix / "share/libtheora-ogg.identity").read_text().strip() != lock["ogg_manifest_sha256"][mode]
            or not {"lib/libogg.a", "lib/pkgconfig/ogg.pc", "share/ogg-profile"} <= ogg_files.keys()
            or (ogg / "share/ogg-profile").read_text().strip() != mode):
        raise ValueError("Fermeture Theora/Ogg incomplète ou différente")
    for archive in ("libtheora.a", "libtheoraenc.a", "libtheoradec.a"):
        with (prefix / "lib" / archive).open("rb") as stream:
            if stream.read(8) != b"!<arch>\n":
                raise ValueError("Archive Theora invalide : " + archive)
    return {"prefix": str(prefix), "ogg": str(ogg), "version": proof["version"]}
