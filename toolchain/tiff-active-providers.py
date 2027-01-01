#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester la fermeture TIFF core reconstruite pour le SDK consommateur actuel."""
import argparse
import json
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
FAMILIES={"xz":"liblzma","zstd":"zstd","libjpeg-turbo":"libjpeg-turbo","libwebp":"libwebp"}


def resolve(sdk,mode,explicit=None,rich=False):
    if mode not in ("debug","release") or not sdk.is_absolute() or sdk.resolve()!=sdk:
        raise ValueError("SDK ou profil TIFF invalide")
    lock_path=ROOT/"toolchain/libtiff.lock.json"
    old=json.loads(lock_path.read_text())
    lock=json.loads((ROOT/"toolchain/libtiff-active-providers.json").read_text())
    if lock["schema_version"]!=1 or P["digest"](lock_path)!=lock["source_lock_sha256"]:
        raise ValueError("Identité de source TIFF différente")
    try:
        ADDITIVE["verify_provider_sdk"](sdk, lock["sdk_manifest_sha256"], SDK["verify"],
            ROOT/"toolchain/sdk-provider-additions.json")
        relink=False
    except ValueError:
        relink=True
    providers=lock["profiles"][mode]
    if set(providers)!=set(FAMILIES):
        raise ValueError("Fermeture TIFF incomplète")
    families=dict(FAMILIES)
    rich_lock=None
    if rich:
        rich_lock=json.loads((ROOT/"toolchain/libtiff-rich-active-providers.json").read_text())
        if (rich_lock["schema_version"]!=1 or
                rich_lock["core_provider_lock_sha256"]!=P["digest"](ROOT/"toolchain/libtiff-active-providers.json") or
                set(rich_lock["families"])!={"lerc","libdeflate"}):
            raise ValueError("Fermeture TIFF riche non attestée")
        for name,row in rich_lock["families"].items():
            if row["version"]!=old["providers"][name]["version"]:
                raise ValueError("Version TIFF riche différente")
            families[name]=name
            providers[name]={"family":name,"version":row["version"],"manifest_sha256":row["profiles"][mode]}
    if explicit is not None and set(explicit)!=set(families):
        raise ValueError("Fermeture TIFF explicite incomplète")
    roots={}
    inputs=[]
    lines=[]
    for name,family in families.items():
        row=providers[name]
        if row["family"]!=family or row["version"]!=old["providers"][name]["version"]:
            raise ValueError("Fournisseur TIFF non reconnu : "+name)
        root=sdk.parent/("ps4-kit-"+family)/"active"/mode
        if explicit is not None and explicit[name]!=root:
            # Avant migration, seuls les deux préfixes historiques attestés
            # explicitement sélectionnés peuvent servir à la qualification.
            if rich_lock is None or name not in rich_lock["families"]:
                raise ValueError("Fournisseur TIFF différent du préfixe actif : "+name)
            older=sdk.parent/("ps4-kit-"+family)/rich_lock["families"][name]["historical_revision"]/mode
            if explicit[name]!=older:
                raise ValueError("Fournisseur TIFF riche candidat différent : "+name)
            root=older
        if root.resolve()!=root:
            raise ValueError("Préfixe TIFF redirigé")
        field=f"share/{name}-artifacts.sha256"
        inv=P["verified_inventory"](root,{field:row["manifest_sha256"]})
        if relink:
            ADDITIVE["verify_provider_sdk"](sdk, lock["sdk_manifest_sha256"], SDK["verify"],
                ROOT/"toolchain/sdk-provider-additions.json", provider=root,
                package_manifest=row["manifest_sha256"])
        if (root/"share"/(name+"-profile")).read_text().strip()!=mode:
            raise ValueError("Profil de dépendance TIFF différent : "+name)
        roots[name]=str(root)
        lines.append(f'{name} {row["version"]} {row["manifest_sha256"]}')
        inputs.extend(str(root/relative) for relative in sorted(inv))
    zlib=[sdk/"lib/libz.a",sdk/"include/zlib.h",sdk/"include/zconf.h"]
    identity=["version 1.4"]+[f"{P['digest'](x)}  {x.relative_to(sdk)}" for x in zlib]
    marker=Path(roots["libjpeg-turbo"])/"share/libjpeg-turbo-zlib.identity"
    if marker.read_text().splitlines()!=identity:
        raise ValueError("Identité zlib/libjpeg TIFF différente")
    lines=identity+lines
    inputs.extend(str(x) for x in zlib)
    inputs.append(str(sdk/"sdk-manifest.json"))
    if any(any(c in value for c in ";\r\n") for value in (str(sdk),*roots.values(),*inputs)):
        raise ValueError("Chemin TIFF ambigu")
    return {"roots":roots,"inputs":inputs,"identity":lines,"relink":relink,"sdk_manifest_sha256":lock["sdk_manifest_sha256"]}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    parser.add_argument("providers",nargs="*",type=Path)
    parser.add_argument("--rich",action="store_true")
    args=parser.parse_args()
    try:
        names=[*FAMILIES, *(("lerc","libdeflate") if args.rich else ())]
        if args.providers and len(args.providers)!=len(names):
            raise ValueError("Nombre de préfixes TIFF incorrect")
        explicit=dict(zip(names,args.providers)) if args.providers else None
        print("\n".join(resolve(args.sdk,args.mode,explicit,args.rich)["identity"]))
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"Fermeture TIFF refusée : {error}\n")
