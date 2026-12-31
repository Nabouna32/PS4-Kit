#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Sélectionner la fermeture statique JXL active pour SDL2_image."""
import argparse
import json
from pathlib import Path
import runpy
import subprocess

ROOT=Path(__file__).resolve().parents[1]
JXL=runpy.run_path(str(ROOT/"toolchain/qualify-libjxl-consumer.py"))
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
FAMILIES=("libjxl","highway","brotli","lcms2")
LIBRARIES={"jxl":"libjxl","jxl_cms":"libjxl","hwy":"highway",
           "brotlicommon":"brotli","brotlienc":"brotli","brotlidec":"brotli","lcms2":"lcms2"}
DEFINES={"-DHWY_STATIC_DEFINE","-DHWY_COMPILE_ONLY_STATIC=1","-DHWY_BASELINE_TARGETS=HWY_SSE4",
         "-DJXL_STATIC_DEFINE","-DJXL_CMS_STATIC_DEFINE"}


def absolute_flags(cflags,libs,roots):
    includes=[]
    for flag in cflags:
        if flag.startswith("-I"):
            directory=Path(flag[2:]).resolve(strict=True)
            if directory not in {p/"include" for p in roots.values()}:
                raise ValueError("En-tête JXL hors fermeture")
            includes.append("-I"+str(directory))
        elif flag in DEFINES:
            includes.append(flag)
        else:
            raise ValueError("Option JXL C/CPP inattendue : "+flag)
    result=[]
    found=set()
    for flag in libs:
        if flag.startswith("-L"):
            if Path(flag[2:]).resolve(strict=True) not in {p/"lib" for p in roots.values()}:
                raise ValueError("Répertoire JXL hors fermeture")
            continue
        if flag in ("-lm","-lc++","-lc++abi","-pthread"):
            result.append(flag)
            continue
        name=flag[2:] if flag.startswith("-l") else ""
        if name not in LIBRARIES:
            raise ValueError("Bibliothèque JXL hors fermeture : "+flag)
        archive=roots[LIBRARIES[name]]/"lib"/("lib"+name+".a")
        if archive.resolve()!=archive or not archive.is_file():
            raise ValueError("Archive JXL absente ou redirigée : "+str(archive))
        found.add(name)
        result.append(str(archive))
    if found!=LIBRARIES.keys() or "-lc++" not in result:
        raise ValueError("Fermeture de liaison JXL incomplète")
    if any(any(c in flag for c in ";\r\n") for flag in (*includes,*result)):
        raise ValueError("Drapeau CMake JXL ambigu")
    return includes,result


def resolve(sdk,mode):
    if mode not in ("debug","release") or not sdk.is_absolute() or sdk.resolve()!=sdk:
        raise ValueError("SDK ou profil JXL invalide")
    roots={name:sdk.parent/("ps4-kit-"+name)/"active"/mode for name in FAMILIES}
    inputs=[]
    for name,prefix in roots.items():
        relative="share/"+name+"-artifacts.sha256"
        manifest=prefix/relative
        inventory=P["verified_inventory"](prefix,{relative:P["digest"](manifest)})
        inputs.extend(str(prefix/name) for name in sorted(inventory))
    jxl=roots["libjxl"]
    if (jxl/"share/libjxl.lock.json").read_bytes()!=(ROOT/"toolchain/libjxl.lock.json").read_bytes() or (
        jxl/"share/sdk-manifest.sha256").read_text().strip()!=JXL["sha"](sdk/"sdk-manifest.json"):
        raise ValueError("Provenance libjxl active différente")
    cflags,libs,_=JXL["resolve_flags"](mode,sdk,*(roots[n] for n in FAMILIES),threads=False)
    cflags,libs=absolute_flags(cflags,libs,roots)
    return {"cflags":cflags,"libs":libs,"inputs":inputs}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    args=parser.parse_args()
    try:
        print(json.dumps(resolve(args.sdk,args.mode)))
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"SDL2_image JXL refusé : {error}\n")
