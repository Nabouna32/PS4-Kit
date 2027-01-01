#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester le profil de cryptographie portable ; pas de mémoire protégée."""
import argparse
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))
ADDITIVE = runpy.run_path(str(ROOT / "toolchain/verify-sdk-additive.py"))


def resolve(sdk, mode):
    if mode not in ("host", "debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil Sodium invalide")
    proof = json.loads((ROOT / "toolchain/libsodium-active.lock.json").read_text())
    source = ROOT / "toolchain/libsodium.lock.json"
    record = json.loads(source.read_text())
    if (proof["schema_version"] != 1 or proof["version"] != record["version"]
            or P["digest"](source) != proof["source_lock_sha256"]
            or proof["capability"] != "system-entropy-no-protected-allocation"
            or proof["consumer_sdk_manifest_sha256"] != record["sdk_manifest_sha256"]):
        raise ValueError("Contrat Sodium différent")
    ADDITIVE["verify_provider_sdk"](sdk, proof["consumer_sdk_manifest_sha256"], SDK["verify"],
                                   ROOT / "toolchain/sdk-provider-additions.json",
        provider=sdk.parent/"ps4-kit-libsodium/active"/mode, package_manifest=proof["profiles"][mode])
    prefix = sdk.parent / "ps4-kit-libsodium" / "active" / mode
    files = P["verified_inventory"](prefix, {"share/libsodium-artifacts.sha256": proof["profiles"][mode]})
    required = {"include/sodium.h", "include/sodium/version.h", "lib/libsodium.a",
                "lib/pkgconfig/libsodium.pc", "lib/cmake/Sodium/SodiumConfig.cmake",
                "share/libsodium-profile", "share/libsodium-capability",
                "share/sdk-manifest.sha256", "share/libsodium.lock.json",
                "share/libsodium-1.0.23-orbis-profile.patch",
                "share/licenses/libsodium/LICENSE", "share/licenses/libsodium/AUTHORS",
                "share/licenses/libsodium/NOTICES.txt", "share/licenses/libsodium/CC0-1.0.txt"}
    capability = "native-host" if mode == "host" else proof["capability"]
    header = (prefix / "include/sodium/version.h").read_text().splitlines()
    if (not required <= files.keys()
            or files["share/libsodium.lock.json"] != proof["source_lock_sha256"]
            or files["share/libsodium-1.0.23-orbis-profile.patch"] != record["patch_sha256"]
            or files["share/licenses/libsodium/LICENSE"] != record["license_sha256"]
            or files["share/licenses/libsodium/AUTHORS"] != record["authors_sha256"]
            or files["share/licenses/libsodium/NOTICES.txt"] != proof["notices_sha256"]
            or files["share/licenses/libsodium/CC0-1.0.txt"] != proof["cc0_sha256"]
            or (prefix / "share/sdk-manifest.sha256").read_text().strip() != record["sdk_manifest_sha256"]
            or (prefix / "share/libsodium-profile").read_text().strip() != mode
            or (prefix / "share/libsodium-capability").read_text().strip() != capability
            or "#define SODIUM_LIBRARY_MINIMAL 1" not in header
            or ("#define SODIUM_LIBRARY_PS4_KIT_ORBIS 1" in header) != (mode != "host")):
        raise ValueError("Profil Sodium incomplet ou modifié")
    with (prefix / "lib/libsodium.a").open("rb") as stream:
        if stream.read(8) != b"!<arch>\n":
            raise ValueError("Archive Sodium invalide")
    return {"prefix": str(prefix), "version": proof["version"], "capability": capability}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    args = parser.parse_args()
    print(json.dumps(resolve(args.sdk, args.mode)))
