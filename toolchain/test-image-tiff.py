#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier SDL2_image au TIFF exact, puis vérifier le cache."""
import argparse
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SDL=runpy.run_path(str(ROOT/"toolchain/qualify-sdl2-provider.py"))
TIFF=runpy.run_path(str(ROOT/"toolchain/image-tiff-provider.py"))


def qualify(sdk,image,work,provider=None):
    sdk,image,work=(p.absolute() for p in (sdk,image,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,image,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,1_000_000_000)
    with tempfile.TemporaryDirectory(prefix="image-tiff-",dir=work) as temp:
        path=Path(temp)
        trace=path/"trace.cmake"
        trace.write_text("add_link_options(-Wl,-t)\n")
        for mode,enabled,jxl in (("debug",True,False),("release",True,True),("debug",False,False)):
            build=path/(mode+("-tiff" if enabled else "-base"))
            args=["cmake","-S",str(ROOT/"samples/image"),"-B",str(build),"-G","Ninja",
                  "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                  "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DCMAKE_PROJECT_INCLUDE="+str(trace),
                  "-DSDL_IMAGE_ARCHIVE="+str(image), "-DSDL_IMAGE_TIFF="+("ON" if enabled else "OFF"),
                  "-DSDL_IMAGE_WEBP="+("ON" if jxl else "OFF"),
                  "-DSDL_IMAGE_AVIF="+("ON" if jxl else "OFF"),
                  "-DSDL_IMAGE_JXL="+("ON" if jxl else "OFF")]
            prefix=provider/mode/"prefix" if provider else None
            expected=TIFF["resolve"](sdk,mode,prefix)
            if enabled and prefix:
                args.append("-DSDL_IMAGE_TIFF_PREFIX="+str(prefix))
            subprocess.run(args,check=True)
            for target in ("probe-c","probe-cpp"):
                result=subprocess.run(["cmake","--build",str(build),"--target",target,"--parallel","4"],
                                      capture_output=True,text=True)
                SDL["verify_trace"](result,sdk.parent/"ps4-kit-sdl2/active"/mode/"lib/libSDL2.a",sdk)
                archive=Path(expected["prefix"])/"lib/libtiff.a"
                if (str(archive) in result.stdout)!=enabled:
                    raise ValueError("Archive TIFF inattendue ou absente")
                if enabled:
                    roots=expected["roots"]
                    paths=[sdk/"lib/libz.a"]+[Path(roots[name])/"lib"/lib for name,lib in
                        (("xz","liblzma.a"),("zstd","libzstd.a"),("libjpeg-turbo","libjpeg.a"),
                         ("libwebp","libwebp.a"),("libwebp","libsharpyuv.a"))]
                    for dep in paths:
                        hits=[line.split("(",1)[0].strip() for line in result.stdout.splitlines()
                              if "/"+dep.name in line]
                        if str(dep) not in hits or any(hit!=str(dep) for hit in hits):
                            raise ValueError("Fermeture TIFF inattendue : "+str(dep)+" "+str(hits[:3]))
                    symbols=subprocess.check_output(["llvm-nm","--defined-only",str(build/target)],text=True)
                    for name in ("IMG_LoadTIF_RW","TIFFClientOpen","TIFFReadRGBAImageOriented"):
                        if not any(row.endswith(" "+name) for row in symbols.splitlines()):
                            raise ValueError("Symbole TIFF absent : "+name)
                    if "libtiffxx.a" in result.stdout or "libwebpdecoder.a" in result.stdout:
                        raise ValueError("Fermeture TIFF dupliquée ou C++ non requise")
                if jxl and "ps4-kit-libjxl/active/release/lib/libjxl.a" not in result.stdout:
                    raise ValueError("Fermeture JPEG XL simultanée absente")
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/target)],check=True)
            subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
            second=subprocess.check_output(["cmake","--build",str(build),"--parallel","4"],text=True)
            if "no work to do" not in second:
                raise ValueError("Cache image invalidé sans changement : "+second)
            print("PASS",mode,"TIFF="+str(enabled),"JXL="+str(jxl),"C/C++, archives exactes et cache ; aucun test matériel",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","image","workspace"):
        parser.add_argument(name,type=Path)
    parser.add_argument("--provider",type=Path)
    args=parser.parse_args()
    try:
        qualify(args.sdk,args.image,args.workspace,args.provider)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"SDL2_image TIFF refusé : {error}\n")
