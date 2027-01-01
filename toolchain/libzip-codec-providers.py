#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les fournisseurs de compression du profil riche libzip."""
import argparse
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
CONTRACT = {
    "bzip2": ("bzip2", "libbz2.a", "bzip2.pc", "1.0.8"),
    "liblzma": ("xz", "liblzma.a", "liblzma.pc", "5.8.5"),
    "zstd": ("zstd", "libzstd.a", "libzstd.pc", "1.6.0"),
}


def resolve_one(sdk, mode, family, data):
    if (mode not in ("host", "debug", "release") or family not in CONTRACT
            or not sdk.is_absolute() or sdk.resolve() != sdk):
        raise ValueError("SDK, profil ou codec de compression invalide")
    name, archive, module, version = CONTRACT[family]
    path = Path(data["root"])
    expected = Path("ps4-kit-" + family) / "active" / mode
    if mode == "host" and family == "liblzma":
        expected = Path("ps4-kit-" + family) / data["sha256"] / mode
    manifest = "share/" + name + "-artifacts.sha256"
    if path != expected or data["manifest"] != manifest or data["version"] != version:
        raise ValueError("Fournisseur de compression étranger : " + family)
    root = sdk.parent / path
    files = P["verified_inventory"](root, {manifest: data["sha256"]})
    pc = "lib/pkgconfig/" + module
    if not {"lib/" + archive, pc} <= files.keys():
        raise ValueError("Fournisseur de compression incomplet : " + family)
    with (root / "lib" / archive).open("rb") as stream:
        if stream.read(8) != b"!<arch>\n":
            raise ValueError("Archive de compression non statique : " + family)
    lines = (root / pc).read_text().splitlines()
    versions = [line.partition(":")[2].strip() for line in lines if line.startswith("Version:")]
    if versions != [version]:
        raise ValueError("Version de compression différente : " + family)
    return root, files


def resolve(sdk, mode, lock=None):
    if mode not in ("host", "debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil libzip invalide")
    if lock is None:
        lock = json.loads((ROOT / "toolchain/libzip.lock.json").read_text())
    entries = lock["rich_codecs"]["providers"][mode]
    if set(entries) != set(CONTRACT):
        raise ValueError("Fermeture de compression libzip incomplète")
    roots, inputs = {}, []
    for family in CONTRACT:
        root, files = resolve_one(sdk, mode, family, entries[family])
        roots[family] = str(root)
        inputs.extend(str(root / relative) for relative in files)
    return {"roots": roots, "inputs": inputs}


def qualify_independent(sdk, mode, family):
    """Réutiliser la fermeture attestée sans exiger libzip ni les autres codecs."""
    if mode not in ("debug", "release") or family not in CONTRACT:
        raise ValueError("Profil indépendant de compression invalide")
    source = ROOT / "toolchain/libzip.lock.json"
    proof = json.loads((ROOT / "toolchain/libzip-active.lock.json").read_text())
    lock = json.loads(source.read_text())
    if (proof["schema_version"] != 1 or proof["version"] != lock["version"]
            or P["digest"](source) != proof["source_lock_sha256"]):
        raise ValueError("Attestation libzip de compression modifiée")
    sdk_api = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))
    additive = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
    additive["verify_provider_sdk"](sdk, lock["sdk_manifest_sha256"], sdk_api["verify"],
                                    ROOT / "toolchain/sdk-provider-additions.json",
        provider=sdk.parent/("ps4-kit-"+family)/"active"/mode, package_manifest=lock["rich_codecs"]["providers"][mode][family]["sha256"])
    root, files = resolve_one(sdk, mode, family, lock["rich_codecs"]["providers"][mode][family])
    label = CONTRACT[family][0]
    marker = "share/" + label + "-profile"
    if marker not in files or (root / marker).read_text().strip() != mode:
        raise ValueError("Profil de compression différent : " + family)
    return {"prefix": str(root), "manifest_sha256": lock["rich_codecs"]["providers"][mode][family]["sha256"]}


def verify_cache(cache, roots, zlib, limits):
    """Refuser la détection implicite d'un autre codec ou un budget ignoré."""
    bzip2, xz, zstd = (str(roots[name]) for name in ("bzip2", "liblzma", "zstd"))
    expected = {
        "ENABLE_BZIP2": "ON", "ENABLE_LZMA": "ON", "ENABLE_ZSTD": "ON",
        "BZIP2_INCLUDE_DIR": bzip2 + "/include",
        "BZIP2_LIBRARY_DEBUG": bzip2 + "/lib/libbz2.a",
        "BZIP2_LIBRARY_RELEASE": bzip2 + "/lib/libbz2.a",
        "LIBLZMA_INCLUDE_DIR": xz + "/include", "LIBLZMA_LIBRARY": xz + "/lib/liblzma.a",
        "zstd_INCLUDE_DIR": zstd + "/include", "zstd_STATIC_LIBRARY": zstd + "/lib/libzstd.a",
        "zstd_SHARED_LIBRARY": "", "zstd_DLL": "",
        "LZMA_WINDOW_LIMIT": str(limits["lzma_decoder_bytes"]),
        "ZLIB_INCLUDE_DIR": str(zlib) + "/include", "ZLIB_LIBRARY": str(zlib) + "/lib/libz.a",
    }
    found = {}
    for line in cache.read_text().splitlines():
        if line.startswith(("#", "//")) or "=" not in line or ":" not in line.split("=", 1)[0]:
            continue
        key = line.split(":", 1)[0]
        if key in expected:
            if key in found:
                raise ValueError(f"Sélection CMake dupliquée : {key}")
            found[key] = line.split("=", 1)[1]
    if found != expected:
        raise ValueError("Sélection CMake libzip différente : " +
                         ", ".join(sorted(key for key in expected if found.get(key) != expected[key])))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    parser.add_argument("--cache", type=Path)
    parser.add_argument("--zlib", type=Path)
    args = parser.parse_args()
    lock = json.loads((ROOT / "toolchain/libzip.lock.json").read_text())
    value = resolve(args.sdk, args.mode, lock)
    if args.cache:
        if not args.zlib:
            parser.error("--cache exige --zlib")
        verify_cache(args.cache, value["roots"], args.zlib, lock["rich_codecs"]["limits"])
    print(json.dumps(value, sort_keys=True))
