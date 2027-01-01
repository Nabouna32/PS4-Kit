#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attest independent Matroska and Mbed TLS consumer closures."""
import argparse
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))
ADDITIVE = runpy.run_path(str(ROOT / "toolchain/verify-sdk-additive.py"))
FAMILIES = {"matroska": "matroska", "mbedtls": "mbedtls-4.3"}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def resolve(sdk, family, mode):
    if family not in FAMILIES or mode not in ("host", "debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("Famille, profil ou SDK invalide")
    label = FAMILIES[family]
    source = ROOT / "toolchain" / (label + ".lock.json")
    proof_path = ROOT / "toolchain" / (label + "-active.lock.json")
    record = json.loads(source.read_text())
    proof = json.loads(proof_path.read_text())
    source_sha = P["digest"](source)
    require(proof["schema_version"] == 1 and proof["version"] == record["version"]
            and proof["source_lock_sha256"] == source_sha
            and set(proof["profiles"]) == {"host", "debug", "release"},
            "Verrou source ou profils du fournisseur divergents")
    prefix = sdk.parent / ("ps4-kit-" + family) / "active" / mode
    marker = f"share/{family}-profile"
    lock = f"share/{label}.lock.json"
    files = P["verified_inventory"](prefix, {f"share/{family}-artifacts.sha256": proof["profiles"][mode]})
    require({marker, lock, "share/sdk-manifest.sha256"} <= files.keys()
            and files[lock] == source_sha
            and (prefix/marker).read_text().strip() == mode,
            "Provenance du fournisseur divergente")
    # Origin is authenticated by the active package inventory, not by the
    # historical source lock's SDK used for its first build.
    sdksha=(prefix/"share/sdk-manifest.sha256").read_text().strip()
    require(len(sdksha)==64 and all(c in "0123456789abcdef" for c in sdksha),
            "Origine SDK invalide")
    ADDITIVE["verify_provider_sdk"](sdk, sdksha, SDK["verify"],
                                   ROOT / "toolchain/sdk-provider-additions.json",
        provider=prefix, package_manifest=proof["profiles"][mode])
    args, pc = [], {}
    if family == "matroska":
        required = {"lib/libebml.a", "lib/libmatroska.a", "lib/pkgconfig/libebml.pc",
                    "lib/pkgconfig/libmatroska.pc", "lib/cmake/EBML/EBMLConfig.cmake",
                    "lib/cmake/Matroska/MatroskaConfig.cmake"}
        require(required <= files.keys(), "Fermeture EBML/Matroska incomplète")
        for name in ("libebml", "libmatroska"):
            notice = "share/licenses/" + name + "/LICENSE.LGPL"
            require(files.get(notice) == record["sources"][name]["license_sha256"],
                    "Licence Matroska divergente")
        utf = sdk.parent / "ps4-kit-utfcpp/active/common"
        # Legacy package keeps the historical header closure; new packages
        # carry an inventoried marker of the exact headers used to build.
        utfsha=(prefix/"share/utfcpp-manifest.sha256").read_text().strip() if "share/utfcpp-manifest.sha256" in files else record["utfcpp_manifest_sha256"]
        require(len(utfsha)==64 and all(c in "0123456789abcdef" for c in utfsha),
                "Origine UtfCpp invalide")
        inputs = P["verified_inventory"](utf, {"share/utfcpp-artifacts.sha256": utfsha})
        config = "share/utf8cpp/cmake/utf8cppConfig.cmake"
        module = "lib/pkgconfig/utf8cpp.pc"
        require({config, module, "share/utfcpp-profile"} <= inputs.keys()
                and (utf/"share/utfcpp-profile").read_text().strip() == "header-only",
                "Fermeture UtfCpp incomplète")
        args = ["-Dutf8cpp_DIR=" + str((utf/config).parent)]
        pc = {"utf8cpp": str(utf/module)}
    else:
        required = {"lib/libmbedtls.a", "lib/libmbedx509.a", "lib/libmbedcrypto.a",
                    "lib/libtfpsacrypto.a", "lib/pkgconfig/mbedtls.pc",
                    "lib/pkgconfig/mbedcrypto.pc", "lib/pkgconfig/mbedx509.pc",
                    "lib/pkgconfig/tfpsacrypto.pc", "lib/cmake/MbedTLS/MbedTLSConfig.cmake",
                    "lib/cmake/TF-PSA-Crypto/TF-PSA-CryptoConfig.cmake", "include/psa/crypto_config.h"}
        require(required <= files.keys(), "Fermeture statique Mbed TLS incomplète")
        require(files["lib/libmbedcrypto.a"] == files["lib/libtfpsacrypto.a"], "Alias crypto divergent")
        for name, fingerprint in record["license_sha256"].items():
            require(files.get("share/licenses/mbedtls/" + name) == fingerprint, "Licence Mbed TLS divergente")
        config = (prefix/"include/psa/crypto_config.h").read_text().splitlines()
        require(("#define MBEDTLS_PSA_DRIVER_GET_ENTROPY" in config) == (mode != "host")
                and ("#define MBEDTLS_PSA_BUILTIN_GET_ENTROPY" in config) == (mode == "host"),
                "Profil entropie Mbed TLS divergent")
        metadata = (prefix/"lib/pkgconfig/mbedtls.pc").read_text().splitlines()
        require(("Libs.private: -lSceNet" in metadata) == (mode != "host"), "Dépendance réseau Mbed TLS divergente")
    return {"prefix": str(prefix), "version": proof["version"], "cmake_args": args, "pkg_config_files": pc}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("family", choices=FAMILIES)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    args = parser.parse_args()
    print(json.dumps(resolve(args.sdk, args.family, args.mode)))
