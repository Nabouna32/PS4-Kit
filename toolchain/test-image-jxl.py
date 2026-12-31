#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier SDL2_image avec le fournisseur actif JPEG XL sans construire libjxl."""
import argparse
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SDL=runpy.run_path(str(ROOT/"toolchain/qualify-sdl2-provider.py"))
JXL=runpy.run_path(str(ROOT/"toolchain/image-jxl-flags.py"))


def qualify(sdk,image,work):
    sdk,image,work=(p.absolute() for p in (sdk,image,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,image,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,1_000_000_000)
    with tempfile.TemporaryDirectory(prefix="image-jxl-",dir=work) as temp:
        path=Path(temp)
        trace=path/"trace.cmake"
        trace.write_text("add_link_options(-Wl,-t)\n")
        for mode,enabled in (("debug",True),("release",True),("debug",False)):
            build=path/(mode+("-jxl" if enabled else "-base"))
            args=["cmake","-S",str(ROOT/"samples/image"),"-B",str(build),"-G","Ninja",
                  "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                  "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DCMAKE_PROJECT_INCLUDE="+str(trace),
                  "-DSDL_IMAGE_ARCHIVE="+str(image), "-DSDL_IMAGE_JXL="+("ON" if enabled else "OFF")]
            subprocess.run(args,check=True)
            jxl=JXL["resolve"](sdk,mode)
            for target in ("probe-c","probe-cpp"):
                result=subprocess.run(["cmake","--build",str(build),"--target",target,"--parallel","4"],
                                      capture_output=True,text=True)
                SDL["verify_trace"](result,sdk.parent/"ps4-kit-sdl2/active"/mode/"lib/libSDL2.a",sdk)
                # La fermeture exacte doit figurer dans la vraie commande
                # de liaison. Highway est statique/header-only pour les
                # appels retenus : l'archive peut ne fournir aucun membre.
                command=subprocess.check_output(["ninja","-C",str(build),"-t","commands",target],text=True).splitlines()[-1]
                for lib in jxl["libs"]:
                    if not lib.startswith("/"):
                        continue
                    if (lib in command)!=enabled:
                        raise ValueError("Archive JXL inattendue ou absente de la commande : "+lib)
                    if Path(lib).name!="libhwy.a" and (lib in result.stdout)!=enabled:
                        raise ValueError("Archive JXL inattendue ou absente de la trace : "+lib)
                if enabled:
                    symbols=subprocess.check_output(["llvm-nm","--defined-only",str(build/target)],text=True)
                    for name in ("IMG_LoadJXL_RW","JxlDecoderCreate","JxlEncoderCreate"):
                        if not any(row.endswith(" "+name) for row in symbols.splitlines()):
                            raise ValueError("Symbole JXL absent : "+name)
                    if "libstdc++" in result.stdout or "libstdc++" in command:
                        raise ValueError("Runtime C++ hôte lié à la cible")
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/target)],check=True)
            subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
            second=subprocess.check_output(["cmake","--build",str(build),"--parallel","4"],text=True)
            if "no work to do" not in second:
                raise ValueError("Cache image invalidé sans changement : "+second)
            print("PASS",mode,"JXL="+str(enabled),"C/C++, archives exactes, cache ; aucun test matériel",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","image","workspace"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    try:
        qualify(args.sdk,args.image,args.workspace)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"SDL2_image JXL refusé : {error}\n")
