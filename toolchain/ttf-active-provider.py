#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester la paire active de polices et ses fournisseurs de compression."""
import argparse
import json
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
P=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def resolve(sdk,mode):
    if mode not in ("debug","release") or not sdk.is_absolute() or sdk.resolve()!=sdk:
        raise ValueError("SDK ou profil TTF invalide")
    proof=json.loads((ROOT/"toolchain/ttf-active-providers.json").read_text())
    if proof["schema_version"]!=1:
        raise ValueError("Preuve TTF inconnue")
    profile=proof["profiles"][mode]
    pair=sdk.parent/"ps4-kit-freetype-rich/active"/mode
    try:
        ADDITIVE["verify_provider_sdk"](sdk, proof["sdk_manifest_sha256"], SDK["verify"],
            ROOT/"toolchain/sdk-provider-additions.json")
    except ValueError:
        for name in ("freetype", "harfbuzz"):
            ADDITIVE["verify_provider_sdk"](sdk, proof["sdk_manifest_sha256"], SDK["verify"],
                ROOT/"toolchain/sdk-provider-additions.json", provider=pair/name,
                package_manifest=profile["packages"][name+"/share/"+name+"-artifacts.sha256"])
        for name, sha in profile["dependencies"].items():
            ADDITIVE["verify_provider_sdk"](sdk, proof["sdk_manifest_sha256"], SDK["verify"],
                ROOT/"toolchain/sdk-provider-additions.json", provider=sdk.parent/("ps4-kit-"+name)/"active"/mode,
                package_manifest=sha)
    pair_file=pair/"pair.sha256"
    if P["digest"](pair_file)!=profile["pair_sha256"]:
        raise ValueError("Paire TTF différente")
    roots={}
    inputs=[str(pair_file),str(sdk/"sdk-manifest.json")]
    files={"pair.sha256"}
    lines=[]
    for name in ("freetype","harfbuzz"):
        prefix=pair/name
        rel="share/"+name+"-artifacts.sha256"
        key=name+"/"+rel
        sha=profile["packages"][key]
        inv=P["verified_inventory"](prefix,{rel:sha})
        files.update(name+"/"+f for f in inv)
        inputs.extend(str(prefix/f) for f in sorted(inv))
        lines.append(sha+"  "+key)
        if (prefix/"share"/(name+"-profile")).read_text().strip()!=mode:
            raise ValueError("Profil TTF différent : "+name)
        roots[name]=str(prefix)
    if pair_file.read_text().splitlines()!=lines or P["files"](pair)!=files:
        raise ValueError("Inventaire de la paire TTF différent")
    identity=["version 1.4"]+[f"{P['digest'](sdk/f)}  {f}" for f in
                              ("lib/libz.a","include/zlib.h","include/zconf.h")]
    inputs.extend(str(sdk/f) for f in ("lib/libz.a","include/zlib.h","include/zconf.h"))
    dep_lines=[]
    for name in ("bzip2","libpng","brotli"):
        prefix=sdk.parent/("ps4-kit-"+name)/"active"/mode
        rel="share/"+name+"-artifacts.sha256"
        sha=profile["dependencies"][name]
        inv=P["verified_inventory"](prefix,{rel:sha})
        if (prefix/"share"/(name+"-profile")).read_text().strip()!=mode:
            raise ValueError("Profil TTF dépendance différent : "+name)
        inputs.extend(str(prefix/f) for f in sorted(inv))
        dep_lines.extend((mode,sha+"  "+name+"-artifacts.sha256"))
        roots[name]=str(prefix)
    for name,expected in (("freetype","rich-final"),("harfbuzz","ft-bootstrap-build")):
        share=Path(roots[name])/"share"
        if ((share/(name+"-feature-profile")).read_text().strip()!=expected or
                (share/(name+"-zlib.identity")).read_text().splitlines()!=identity):
            raise ValueError("Fermeture de polices différente : "+name)
        deps=list(dep_lines)
        if name=="freetype":
            deps.append(profile["packages"]["harfbuzz/share/harfbuzz-artifacts.sha256"]+"  harfbuzz-artifacts.sha256")
        if (share/(name+"-dependencies.sha256")).read_text().splitlines()!=deps:
            raise ValueError("Dépendances de polices différentes : "+name)
    if any(any(c in value for c in ";\r\n") for value in (str(sdk),*roots.values(),*inputs)):
        raise ValueError("Chemin TTF ambigu")
    return {"roots":roots,"inputs":inputs}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("mode",choices=("debug","release"))
    args=parser.parse_args()
    try:
        print(json.dumps(resolve(args.sdk,args.mode)))
    except (OSError,ValueError,TypeError,KeyError) as error:
        parser.exit(1,f"SDL2_ttf refusé : {error}\n")
