#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester le profil libzip et sa fermeture de compression exacte."""
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))
ADDITIVE = runpy.run_path(str(ROOT / "toolchain/verify-sdk-additive.py"))


def resolve(sdk, mode, prefix=None):
    if mode not in ("host", "debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil libzip invalide")
    path = ROOT / "toolchain/libzip.lock.json"
    lock = json.loads(path.read_text())
    proof = json.loads((ROOT / "toolchain/libzip-active.lock.json").read_text())
    if (proof["schema_version"] != 1 or proof["version"] != lock["version"]
            or P["digest"](path) != proof["source_lock_sha256"]
            or P["digest"](ROOT / f"toolchain/libzip-{lock['version']}-entropy.patch") != lock["patch_sha256"]
            or P["digest"](ROOT / f"toolchain/libzip-{lock['version']}-codec-budget.patch")
            != lock["rich_codecs"]["patch_sha256"]):
        raise ValueError("Source libzip différente")
    ADDITIVE["verify_provider_sdk"](sdk, lock["sdk_manifest_sha256"], SDK["verify"],
                                    ROOT / "toolchain/sdk-provider-additions.json",
        provider=prefix or sdk.parent/"ps4-kit-libzip/active"/mode, package_manifest=proof["profiles"][mode])
    family = sdk.parent / "ps4-kit-libzip"
    active = family / "active" / mode
    if prefix is None:
        prefix = active
    elif prefix not in (active, family / "candidate" / mode):
        raise ValueError("Préfixe libzip étranger")
    files = P["verified_inventory"](prefix, {"share/libzip-artifacts.sha256": proof["profiles"][mode]})
    required = {"include/zip.h", "include/zipconf.h", "lib/libzip.a",
                "lib/pkgconfig/libzip.pc", "lib/cmake/libzip/libzip-config.cmake",
                "lib/cmake/libzip/libzip-config-version.cmake", "share/libzip.lock.json",
                "share/libzip-zlib.sha256", "share/sdk-manifest.sha256",
                "share/libzip-profile", "share/licenses/libzip/LICENSE",
                "share/licenses/libzip/SipHash-CC0.txt"}
    if (not required <= files.keys() or files["share/libzip.lock.json"] != proof["source_lock_sha256"]
            or files["share/licenses/libzip/LICENSE"] != lock["license_sha256"]
            or files["share/licenses/libzip/SipHash-CC0.txt"] != lock["siphash_notice_sha256"]
            or (prefix / "share/libzip-profile").read_text().strip() != mode
            or (prefix / "share/sdk-manifest.sha256").read_text().strip() != lock["sdk_manifest_sha256"]):
        raise ValueError("Paquet libzip incomplet ou modifié")
    zlib = sdk
    if mode == "host":
        zlib = sdk.parent / "ps4-kit-zlib" / lock["host_zlib_manifest_sha256"] / "host"
        P["verified_inventory"](zlib, {"share/zlib-artifacts.sha256": lock["host_zlib_manifest_sha256"]})
    expected = lock["zlib_files"]["host" if mode == "host" else "target"]
    content = "".join(f"{sha}  {name}\n" for name, sha in sorted(expected.items()))
    if (prefix / "share/libzip-zlib.sha256").read_text() != content:
        raise ValueError("Fermeture zlib différente")
    for name, sha in expected.items():
        source = zlib / name
        if not source.is_file() or source.resolve() != source or P["digest"](source) != sha:
            raise ValueError("Fournisseur zlib différent")
    with (prefix / "lib/libzip.a").open("rb") as stream:
        if stream.read(8) != b"!<arch>\n":
            raise ValueError("Archive libzip invalide")
    codecs = runpy.run_path(str(Path(__file__).with_name("libzip-codec-providers.py")))["resolve"](sdk, mode, lock)
    return {"prefix": str(prefix), "zlib": str(zlib), "version": proof["version"], **codecs}
