#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Témoin de liaison ELF avec la banque statique VLC existante ; ne jamais exécuter."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import runpy
import subprocess

HERE=Path(__file__).resolve().parent


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def link(sdk, vlc_build, ml, test_source=None, output=None):
    sdk,vlc_build,ml=(p.absolute() for p in (sdk,vlc_build,ml))
    if any(p.resolve()!=p for p in (sdk,vlc_build,ml)):
        raise ValueError("Chemin redirigé")
    proof=json.loads((ml/"build-proof.json").read_text())
    archive=ml/"build/src/libmedialibrary.a"
    build_api=runpy.run_path(str(HERE/"build-medialibrary.py"))
    origin=proof
    proof=build_api["configured_proof"](ml,origin,archive)
    current=digest(sdk/"sdk-manifest.json")
    verified=json.loads(subprocess.check_output([str(HERE.parent/"ps4-kit"),"info",str(sdk),
        "--expect-manifest-sha256",current,"--provider","sqlite","--provider","libjpeg-turbo",
        "--provider","xxhash","--pkg-config-args","debug","--json"],text=True))
    if (proof["mode"]!="debug" or not build_api["same_sdk_payload"](sdk,proof["sdk_manifest_sha256"])
            or build_api["provider_inputs"](verified["packages"])!=build_api["provider_inputs"](proof["providers"])
            or digest(archive)!=proof["medialibrary_sha256"]):
        raise ValueError("Archive/SDK du témoin différents")
    archives=[vlc_build/"lib/.libs/libvlc.a",vlc_build/"src/.libs/libvlccore.a"]
    if {str(p):digest(p) for p in archives}!=proof["vlc_archives"]:
        raise ValueError("LibVLC cible différent")
    bank=build_api["BANK"]["verify"](vlc_build)
    if bank is not None:
        build_api["BANK"]["provider_receipts"](vlc_build,sdk)
    else:
        vlc_proof=json.loads((vlc_build/"link-proof.json").read_text())
        if (digest(vlc_build/"vlc.elf")!=vlc_proof["elf_sha256"] or
                digest(vlc_build/"providers.json")!=vlc_proof["providers_sha256"]):
            raise ValueError("Preuve de lien VLC différente")
    providers=json.loads((vlc_build/"providers.json").read_text())
    roots=[sdk/"lib/pkgconfig"]
    for name,value in providers.items():
        path=sdk.parent/value
        if not path.is_relative_to(sdk.parent) or path.resolve()!=path:
            raise ValueError("Préfixe VLC redirigé")
        roots.append(path/"lib/pkgconfig")
    roots.extend(sdk.parent/f"ps4-kit-{name}/active/debug/lib/pkgconfig" for name in ("sqlite","xxhash"))
    env=os.environ.copy()
    env["PS4_KIT_MODE"]="debug"
    for var in ("PKG_CONFIG_PATH","PKG_CONFIG_SYSROOT_DIR","CPATH","LIBRARY_PATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH"):
        env.pop(var,None)
    env["PKG_CONFIG_LIBDIR"]=":".join(map(str,roots))
    def pc(*names):
        return shlex.split(subprocess.check_output(["pkg-config","--static","--libs",*names],env=env,text=True))
    flags=pc("libavformat","libswscale","libass","vorbisenc","opus","flac","theoraenc","theoradec",
             "speexdsp","libmpg123","soxr","samplerate","fontconfig","libpng","libjpeg","libsmb2",
             "libnfs","libxml-2.0","libbluray","dvdnav","dvdread","libarchive","taglib",
             "libmatroska","libmodplug","libdvbpsi","sqlite3","libxxhash")
    gpu=pc("ps4-kit-zink-cache-guard","egl","glesv2","ps4-kit-egl-compat")
    plugins=(vlc_build/"archives.txt").read_text().splitlines()
    if any(not (vlc_build/p).resolve().is_relative_to(vlc_build) or not (vlc_build/p).is_file()
           for p in plugins):
        raise ValueError("Archive plugin invalide")
    if (test_source is None)!=(output is None):
        raise ValueError("Source et sortie isolée doivent être spécifiées ensemble")
    if test_source is not None:
        test_source=test_source.absolute()
        output=output.absolute()
        if test_source.resolve()!=test_source or not test_source.is_file() or output.exists() or output.resolve()!=output:
            raise ValueError("Source ou sortie de témoin invalide")
        output.mkdir()
        compiler_args=["-std=c++17","-Wall","-Wextra","-Werror",
                       "-I"+str(vlc_build.parent/"include"),"-I"+str(vlc_build/"include")]
    else:
        test_source=HERE/"test-medialibrary-host.cpp"
        output=ml
        compiler_args=["-std=c++14"]
    elf=output/"witness.elf"
    linkmap=output/"witness.map"
    args=[str(sdk/"bin/ps4-kit-c++"),*compiler_args,"-I"+str(ml/"source/include"),
          str(test_source),str(vlc_build/"registry.o"),
          "-Wl,--start-group",str(archive),"lib/.libs/libvlc.a","src/.libs/libvlccore.a",
          "compat/.libs/libcompat.a",*plugins,*flags,"-Wl,--end-group",*gpu,
          "-lScePad","-lSceUserService","-lSceAudioOut","-lSceSysmodule",
          "-lSceCommonDialog","-lSceImeDialog","-lSceVideodec2","-Wl,-Map,"+str(linkmap),"-o",str(elf)]
    with (output/"witness-link.log").open("w") as log:
        subprocess.run(args,cwd=vlc_build,env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
    symbols=subprocess.check_output(["llvm-nm","--defined-only",str(elf)],env=env,text=True).splitlines()
    for symbol in ("NewMediaLibrary","sqlite3_open_v2","jpeg_CreateCompress","libvlc_new"):
        if not any(line.endswith(" T "+symbol) for line in symbols):
            raise ValueError(f"Symbole lié absent : {symbol}")
    # L'amont utilise XXH_INLINE_ALL : le header xxHash du Kit est vérifié lors
    # de la compilation ; l'archive xxHash n'a pas à être extraite si inutilisée.
    if not all(name+"(" in linkmap.read_text() for name in
               ("libmedialibrary.a","libsqlite3.a","libjpeg.a","libvlc.a")):
        raise ValueError("Archives utilisées absentes de la carte de lien")
    (output/"witness-link-proof.json").write_text(json.dumps({
        "sdk_manifest_sha256":current,"build_sdk_manifest_sha256":origin["sdk_manifest_sha256"],
        "medialibrary_sha256":proof["medialibrary_sha256"],
        "vlc_archives":proof["vlc_archives"],
        "elf_sha256":digest(elf),"target_execution":"NOT_PERFORMED"},indent=2)+"\n")
    print("Lien ELF MediaLibrary :",digest(elf),"; pas d'exécution cible.")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","vlc-build","medialibrary-build"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--test-source",type=Path)
    parser.add_argument("--output",type=Path)
    a=parser.parse_args()
    try:
        link(a.sdk,a.vlc_build,a.medialibrary_build,a.test_source,a.output)
    except (OSError,ValueError,TypeError,KeyError,subprocess.CalledProcessError) as error:
        parser.exit(1,f"Lien MediaLibrary : {error}\n")


if __name__=="__main__":
    main()
