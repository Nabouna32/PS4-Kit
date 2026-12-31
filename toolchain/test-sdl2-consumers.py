#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les consommateurs SDL2_image et mixer à la sélection moderne."""
import argparse
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
PROVIDER=runpy.run_path(str(ROOT/"toolchain/qualify-sdl2-provider.py"))
XIPH=runpy.run_path(str(ROOT/"toolchain/verify-xiph-provider.py"))


def qualify(sdk, candidate, xiph, image, mixer, work):
    sdk,candidate,xiph,image,mixer,work=(p.absolute() for p in (sdk,candidate,xiph,image,mixer,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,candidate,xiph,image,mixer,work)):
        raise ValueError("Chemins canoniques requis")
    if work.is_relative_to(sdk):
        raise ValueError("Workspace distinct du SDK requis")
    guard=runpy.run_path(str(ROOT/"scripts/disk_guard.py"))
    guard["admit_build"](work,1_000_000_000)
    automatic = candidate == sdk.parent/"ps4-kit-sdl2/active"
    with tempfile.TemporaryDirectory(prefix="sdl2-consumers-", dir=work) as temporary:
        root=Path(temporary)
        trace=root/"trace.cmake"
        trace.write_text("add_link_options(-Wl,-t)\n")
        for mode in ("debug","release"):
            prefix=candidate/mode
            xiph_prefix=xiph/mode
            XIPH["verify"](xiph_prefix,mode)
            for name in ("image","mixer"):
                build=root/(mode+"-"+name)
                args=["cmake","-S",str(ROOT/"samples"/name),"-B",str(build),"-G","Ninja",
                      "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                      "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DSDL2_PREFIX="+str(prefix),
                      "-DCMAKE_PROJECT_INCLUDE="+str(trace)]
                if name=="image":
                    args.append("-DSDL_IMAGE_ARCHIVE="+str(image))
                    targets=("probe-c","probe-cpp")
                else:
                    args.extend(("-DSDL_MIXER_ARCHIVE="+str(mixer),"-DXIPH_PROVIDER_PREFIX="+str(xiph_prefix)))
                    targets=("probe",)
                if automatic:
                    args = [arg for arg in args if not arg.startswith("-DSDL2_PREFIX=")]
                subprocess.run(args,check=True)
                for target in targets:
                    result=subprocess.run(["cmake","--build",str(build),"--target",target,"--parallel","4"],
                                          capture_output=True,text=True)
                    PROVIDER["verify_trace"](result,prefix/"lib/libSDL2.a",sdk)
                    if str(sdk/"lib/libSDL2main.a") in result.stdout:
                        raise ValueError("Ancien SDL2main lié")
                    if name=="mixer":
                        for component,lib in (("flac","FLAC"),("vorbis","vorbisfile"),("opusfile","opusfile"),
                                              ("opus","opus"),("ogg","ogg")):
                            if str(xiph_prefix/component/"lib"/("lib"+lib+".a")) not in result.stdout:
                                raise ValueError("Dépendance Xiph non sélectionnée : "+lib)
                    subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/target)],check=True)
                subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
                second=subprocess.check_output(["cmake","--build",str(build),"--parallel","4"],text=True)
                if "no work to do" not in second:
                    raise ValueError("Cache consommateur invalidé sans changement : "+name+"\n"+second)
                print("PASS",mode,name,"liaison exacte, cache, aucun test matériel",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","candidate","xiph","image","mixer","workspace"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    try:
        qualify(args.sdk,args.candidate,args.xiph,args.image,args.mixer,args.workspace)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"Consommateurs SDL2 refusés : {error}\n")
