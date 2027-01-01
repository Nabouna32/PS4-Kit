#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester LibArchive LZ4 et la fermeture effective du Kit."""
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
DEPS = {"bzip2":"bzip2","xz":"liblzma","zstd":"zstd","expat":"expat","openssl":"openssl","lz4":"lz4"}
ARCHIVES = {"bzip2":"libbz2.a","xz":"liblzma.a","zstd":"libzstd.a","expat":"libexpat.a",
            "openssl":"libcrypto.a","lz4":"liblz4.a"}


def resolve(sdk, mode):
    if mode not in ("debug","release") or not sdk.is_absolute() or sdk.resolve()!=sdk:
        raise ValueError("SDK ou profil LibArchive invalide")
    proof = json.loads((ROOT/"toolchain/libarchive-lz4-active-providers.json").read_text())
    lock = ROOT/"toolchain/libarchive.lock.json"
    if (proof["schema_version"]!=1 or proof["source_lock_sha256"]!=P["digest"](lock)
            or proof["version"]!=json.loads(lock.read_text())["version"]):
        raise ValueError("Identité LibArchive différente")
    ADDITIVE["verify_provider_sdk"](sdk, proof["sdk_manifest_sha256"], SDK["verify"],
        ROOT/"toolchain/sdk-provider-additions.json",
        provider=sdk.parent/"ps4-kit-libarchive-lz4/active"/mode, package_manifest=proof["profiles"][mode])
    prefix = sdk.parent/"ps4-kit-libarchive-lz4/active"/mode
    inventory = P["verified_inventory"](prefix,{"share/libarchive-artifacts.sha256":proof["profiles"][mode]})
    required = {"include/archive.h","include/archive_entry.h","lib/libarchive.a",
                "lib/cmake/LibArchive/LibArchiveConfig.cmake","lib/pkgconfig/libarchive.pc",
                "share/libarchive-profile","share/libarchive-feature-profile",
                "share/libarchive-dependencies.sha256","share/libarchive-zlib.identity"}
    if (not required<=inventory.keys() or inventory.get("share/libarchive.lock.json")!=proof["source_lock_sha256"]
            or (prefix/"share/libarchive-profile").read_text().strip()!=mode
            or (prefix/"share/libarchive-feature-profile").read_text().strip()!="lz4"):
        raise ValueError("Paquet LibArchive incomplet ou profil différent")
    with (prefix/"lib/libarchive.a").open("rb") as stream:
        if stream.read(8)!=b"!<arch>\n":
            raise ValueError("Archive LibArchive invalide")
    locked = (prefix/"share/libarchive-dependencies.sha256").read_text().splitlines()
    if len(locked)!=len(DEPS):
        raise ValueError("Fermeture LibArchive incomplète")
    roots, inputs = {}, {}
    for (name,family),row in zip(DEPS.items(),locked):
        fingerprint,sep,file = row.partition("  ")
        if not sep or file!=name+"-artifacts.sha256":
            raise ValueError("Dépendance LibArchive étrangère")
        root = sdk.parent/("ps4-kit-"+family)/"active"/mode
        dep = P["verified_inventory"](root,{"share/"+file:fingerprint})
        if ("lib/"+ARCHIVES[name] not in dep or "share/"+name+"-profile" not in dep
                or (root/"share"/(name+"-profile")).read_text().strip()!=mode):
            raise ValueError("Profil de dépendance LibArchive différent")
        roots[name]=str(root)
        inputs.update({str(root/key):value for key,value in dep.items()})
    zlib = "version 1.4\n"+"".join(P["digest"](sdk/key)+"  "+key+"\n"
                           for key in ("lib/libz.a","include/zlib.h","include/zconf.h"))
    if (prefix/"share/libarchive-zlib.identity").read_text()!=zlib:
        raise ValueError("zlib LibArchive différent")
    return {"prefix":str(prefix),"roots":roots,"inputs":inputs}
