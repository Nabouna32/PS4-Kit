#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation des entrées déjà compilées, indépendante du lien final VLC."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

BANK="libvlc-bank-proof.json"
CORE=("lib/.libs/libvlc.a","src/.libs/libvlccore.a","compat/.libs/libcompat.a")
INPUTS=("inputs.json","providers.json","lib/libvlc.pc","include/vlc/libvlc_version.h",
        "registry.o","archives.txt")


def digest(path):
    if not path.is_file() or path.resolve()!=path:
        raise ValueError(f"Fichier de banque absent ou redirigé : {path.name}")
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def header_tree(vlc, source):
    if not isinstance(source,str) or not re.fullmatch(r"[a-f0-9]{40}",source):
        raise ValueError("Commit des en-têtes LibVLC invalide")
    subprocess.run(["git","-C",str(vlc),"diff","--quiet",source,"--","include"],check=True)
    if subprocess.check_output(["git","-C",str(vlc),"status","--porcelain","--","include"],text=True):
        raise ValueError("En-têtes LibVLC modifiés depuis la compilation")
    tree=subprocess.check_output(["git","-C",str(vlc),"ls-tree",source,"include"],text=True)
    if not tree.strip():
        raise ValueError("Arbre des en-têtes LibVLC absent")
    return hashlib.sha256(tree.encode()).hexdigest()


def bank_files(build):
    fixed={name:digest(build/name) for name in CORE+INPUTS}
    names=(build/"archives.txt").read_text().splitlines()
    if not names or len(names)!=len(set(names)):
        raise ValueError("Liste d'archives vide ou dupliquée")
    for name in names:
        path=build/name
        if not name or Path(name).is_absolute() or ".." in Path(name).parts or not path.is_relative_to(build):
            raise ValueError("Archive hors banque")
        if path.suffix!=".a" or name in fixed:
            raise ValueError("Archive incohérente dans la banque")
        fixed[name]=digest(path)
    return fixed


def receipt(build, source):
    if build.resolve()!=build:
        raise ValueError("Banque redirigée")
    inputs=json.loads((build/"inputs.json").read_text())
    providers=json.loads((build/"providers.json").read_text())
    sdk_sha=inputs.get("zlib")
    if not isinstance(sdk_sha,str) or not re.fullmatch(r"[a-f0-9]{64}",sdk_sha):
        raise ValueError("Manifeste SDK de la banque invalide")
    if set(providers)!=set(inputs)-{"zlib"}:
        raise ValueError("Fermeture de fournisseurs de la banque différente")
    return {"schema_version":1,"source":source,"sdk_manifest_sha256":sdk_sha,
            "headers_sha256":header_tree(build.parent,source),"files":bank_files(build)}


def provider_receipts(build, sdk):
    inputs=json.loads((build/"inputs.json").read_text())
    providers=json.loads((build/"providers.json").read_text())
    for name,relative in providers.items():
        if not re.fullmatch(r"[a-zA-Z0-9_-]+",name) or not isinstance(relative,str):
            raise ValueError("Nom de fournisseur invalide")
        path=sdk.parent/relative
        if not path.is_relative_to(sdk.parent) or path.resolve()!=path:
            raise ValueError("Fournisseur de banque redirigé")
        manifest=path/"share"/(name+"-artifacts.sha256")
        if digest(manifest)!=inputs[name]:
            raise ValueError("Manifeste fournisseur de banque différent : "+name)


def record(build, sdk):
    build,sdk=build.absolute(),sdk.absolute()
    if sdk.resolve()!=sdk:
        raise ValueError("SDK redirigé")
    source=subprocess.check_output(["git","-C",str(build.parent),"rev-parse","HEAD"],text=True).strip()
    value=receipt(build,source)
    if digest(sdk/"sdk-manifest.json")!=value["sdk_manifest_sha256"]:
        raise ValueError("SDK dit consommé différent de l'export actif")
    provider_receipts(build,sdk)
    path=build/BANK
    if path.is_symlink():
        raise ValueError("Preuve de banque redirigée")
    with tempfile.NamedTemporaryFile(mode="w",dir=build,prefix=".libvlc-bank-",delete=False) as temp:
        tmp=Path(temp.name)
        try:
            json.dump(value,temp,indent=2)
            temp.write("\n")
            temp.flush()
            tmp.replace(path)
        finally:
            tmp.unlink(missing_ok=True)
    return value


def verify(build):
    build=build.absolute()
    path=build/BANK
    if not path.exists() and not path.is_symlink():
        return None
    if path.resolve()!=path or not path.is_file():
        raise ValueError("Preuve de banque invalide")
    value=json.loads(path.read_text())
    if value!=receipt(build,value["source"]):
        raise ValueError("Preuve de banque LibVLC différente")
    return value


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vlc-build",type=Path,required=True)
    parser.add_argument("--sdk",type=Path,required=True)
    args=parser.parse_args()
    try:
        proof=record(args.vlc_build,args.sdk)
        print(f"Banque LibVLC attestée : {len(proof['files'])} fichiers ; sans lien final.")
    except (OSError,ValueError,TypeError,KeyError,subprocess.CalledProcessError) as error:
        parser.exit(1,f"Banque LibVLC : {error}\n")
