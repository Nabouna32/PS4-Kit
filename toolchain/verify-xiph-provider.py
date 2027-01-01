#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester un jeu Xiph empaqueté existant, sans compiler d'autres copies."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import re

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
DEPS = {"ogg": (), "opus": (), "vorbis": ("ogg",),
        "opusfile": ("ogg","opus"), "flac": ("ogg",)}


def verify(root, mode):
    root=root.absolute()
    if root.resolve()!=root or not root.is_dir() or mode not in ("host","debug","release"):
        raise ValueError("Préfixe Xiph non canonique ou profil invalide")
    lock=json.loads((ROOT/"toolchain/xiph.lock.json").read_text())
    specs={}
    for name in DEPS:
        path=f"{name}/share/{name}-artifacts.sha256"
        specs[path]=P["digest"](root/path)
    inventory=P["verified_inventory"](root,specs)
    sdk_identity=None
    for name, deps in DEPS.items():
        p=root/name/"share"
        declared=json.loads((p/(name+"-identity.json")).read_text())
        if declared.get("profile")!=mode or (p/(name+"-profile")).read_text().strip()!=mode:
            raise ValueError("Profil Xiph différent : "+name)
        source=declared.get("source",{})
        if any(source.get(key)!=lock[name][key] for key in ("url","sha256","license_sha256")):
            raise ValueError("Source Xiph différente : "+name)
        expected={dep:specs[f"{dep}/share/{dep}-artifacts.sha256"] for dep in deps}
        if declared.get("dependencies")!=expected:
            raise ValueError("Fermeture de dépendances Xiph différente : "+name)
        if sdk_identity is None:
            sdk_identity=declared.get("sdk_manifest_sha256")
        if not isinstance(sdk_identity,str) or not re.fullmatch(r"[0-9a-f]{64}",sdk_identity) or declared.get("sdk_manifest_sha256")!=sdk_identity:
            raise ValueError("Provenances Xiph incohérentes")
    return len(inventory)


def historical_specs(mode):
    proof=json.loads((ROOT/"toolchain/xiph-consumption.lock.json").read_text())
    old=json.loads((ROOT/"toolchain/avc-sdk-compatibility.json").read_text())["additional_packages"]
    prefix=f"ps4-kit-xiph/{proof['historical_revision']}/{mode}/"
    specs={key.removeprefix(prefix):sha for key,sha in old.items() if key.startswith(prefix)}
    if proof["schema_version"]!=1 or set(specs)!={f"{n}/share/{n}-artifacts.sha256" for n in DEPS}:
        raise ValueError("Identités historiques Xiph incomplètes")
    return proof,specs


def abi_contract(manifest):
    values={
        "runtime_lock_sha256":manifest.get("runtime_lock_sha256"),
        "openorbis_sha256":manifest.get("openorbis_sha256"),
        "llvm_archive_sha256":manifest.get("prepared_runtime",{}).get("llvm_archive_sha256"),
    }
    if any(not isinstance(value,str) or not re.fullmatch(r"[a-f0-9]{64}",value)
           for value in values.values()):
        raise ValueError("Contrat ABI SDK incomplet")
    return values


def qualify(root,mode,sdk):
    # La provenance et le contrat ABI, pas le commit documentaire, sont
    # déterminants. La liaison effective reste à vérifier par le consommateur.
    amount=verify(root,mode)
    source=json.loads((root/"ogg/share/ogg-identity.json").read_text())["sdk_manifest_sha256"]
    consumer=P["digest"](sdk/"sdk-manifest.json")
    actual=SDK["verify"](sdk,expect_manifest_sha256=consumer)
    if source!=consumer:
        proof,specs=historical_specs(mode)
        if source==proof["source_sdk_manifest_sha256"]:
            P["verified_inventory"](root,specs)
            expected=proof["consumer_sdk_manifest_sha256"]
            if consumer!=expected:
                contract=proof.get("consumer_abi")
                if contract is not None:
                    # Same compiler/runtime ABI, even if unrelated headers,
                    # packaging tools or the SDK commit change. Static
                    # consumers still perform their real link and tests.
                    if abi_contract(actual)!=contract:
                        raise ValueError("Contrat ABI Xiph différent : reconstruire les fournisseurs concernés")
                else:
                    try:
                        ADDITIVE["verify_provider_addition"](sdk,expected,SDK["verify"],
                            ROOT/"toolchain/sdk-provider-additions.json")
                    except (OSError,ValueError,TypeError,KeyError) as error:
                        raise ValueError("Compatibilité du SDK consommateur Xiph non attestée") from error
        else:
            previous=Path.home()/".cache/ps4-kit/sdk-manifests"/(source+".json")
            if not previous.is_file() or previous.is_symlink() or P["digest"](previous)!=source:
                raise ValueError("Origine SDK Xiph non attestée")
            if abi_contract(json.loads(previous.read_text()))!=abi_contract(actual):
                raise ValueError("Contrat ABI Xiph différent : reconstruire les fournisseurs concernés")
    return amount


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("mode",choices=("host","debug","release"))
    parser.add_argument("--sdk",type=Path)
    args=parser.parse_args()
    try:
        print("PASS inventaire Xiph",(qualify(args.root,args.mode,args.sdk) if args.sdk else verify(args.root,args.mode)),"fichiers")
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"Fournisseur Xiph refusé : {error}\n")
