#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester le runtime FlatBuffers en-têtes et le générateur hôte assorti."""
import json
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
MANIFEST="share/flatbuffers-artifacts.sha256"
SOURCE_LOCK="share/flatbuffers.lock.json"
GENERAL_REVISION="25f5297a66f745117e809201908f195052cfa599"


def resolve(sdk,family,mode):
    if (family not in ("flatbuffers","flatbuffers-piers") or mode not in ("debug","release")
            or not sdk.is_absolute() or sdk.resolve()!=sdk):
        raise ValueError("Famille, profil ou SDK FlatBuffers invalide")
    # Ces paquets cible ne contiennent aucun binaire de runtime ; le
    # générateur et le parser sont exclusivement hôte. L'inventaire SDK
    # courant est contrôlé, sans épinglage artificiel d'un ABI d'archive.
    SDK["verify"](sdk)
    if family=="flatbuffers":
        lock=ROOT/"toolchain/flatbuffers.lock.json"
        historical=json.loads((ROOT/"toolchain/avc-sdk-compatibility.json").read_text())["additional_packages"]
        profiles={m:historical[f"ps4-kit-flatbuffers/{GENERAL_REVISION}/{m}/{MANIFEST}"]
                  for m in ("host","debug","release")}
        expected_flatc=None
    else:
        lock=ROOT/"toolchain/flatbuffers-piers.lock.json"
        proof=json.loads((ROOT/"toolchain/flatbuffers-piers-artifacts.json").read_text())
        if proof["schema_version"]!=1 or P["digest"](lock)!=proof["source_lock_sha256"]:
            raise ValueError("Identité FlatBuffers Piers différente")
        profiles=proof["profiles"]
        expected_flatc=proof["flatc_sha256"]
    source_sha=P["digest"](lock)
    version=json.loads(lock.read_text())["version"]
    roots={}
    inputs={}
    for profile in ("host",mode):
        prefix=sdk.parent/("ps4-kit-"+family)/"active"/profile
        if prefix.resolve()!=prefix:
            raise ValueError("Préfixe FlatBuffers redirigé")
        inv=P["verified_inventory"](prefix,{MANIFEST:profiles[profile]})
        if (inv.get(SOURCE_LOCK)!=source_sha or
                (prefix/"share/flatbuffers-profile").read_text().strip()!=profile):
            raise ValueError("Identité FlatBuffers différente")
        required={"include/flatbuffers/flatbuffers.h","include/flatbuffers/base.h",
                  "lib/cmake/flatbuffers/flatbuffers-config.cmake",
                  "lib/pkgconfig/flatbuffers.pc","lib/pkgconfig/flatbuffers-headers.pc"}
        if not required<=inv.keys():
            raise ValueError("Paquet FlatBuffers incomplet")
        if profile=="host":
            if ("bin/flatc" not in inv or "lib/libflatbuffers.a" not in inv or
                    (expected_flatc is not None and inv["bin/flatc"]!=expected_flatc)):
                raise ValueError("Générateur ou parser hôte FlatBuffers non attesté")
            flatc=prefix/"bin/flatc"
            if not flatc.stat().st_mode & 0o111:
                raise ValueError("Générateur FlatBuffers non exécutable")
        elif any(p.startswith("bin/") or p.endswith((".a",".so",".la")) for p in inv):
            raise ValueError("Outil ou parser FlatBuffers cible interdit")
        roots[profile]=prefix
        inputs[profile]=inv
    def headers(profile):
        return {p:h for p,h in inputs[profile].items() if p.startswith("include/flatbuffers/")}
    if headers("host")!=headers(mode):
        raise ValueError("En-têtes FlatBuffers hôte/cible différents")
    return {"version":version,"host_root":str(roots["host"]),"host_manifest":profiles["host"],
            "flatc_sha256":inputs["host"]["bin/flatc"],"target_root":str(roots[mode])}


