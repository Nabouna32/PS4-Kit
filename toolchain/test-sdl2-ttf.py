#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier SDL2_ttf à SDL2 moderne et à la paire FreeType/HarfBuzz du Kit."""
import argparse
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SDL=runpy.run_path(str(ROOT/"toolchain/qualify-sdl2-provider.py"))
PACKAGE=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))


def qualify(sdk, candidate, archive, fonts, bzip2, png, brotli, work):
    sdk,candidate,archive,fonts,bzip2,png,brotli,work=(p.absolute() for p in (sdk,candidate,archive,fonts,bzip2,png,brotli,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,candidate,archive,fonts,bzip2,png,brotli,work)):
        raise ValueError("Chemins canoniques requis")
    if work.is_relative_to(sdk):
        raise ValueError("Workspace distinct du SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,1_000_000_000)
    automatic = candidate == sdk.parent/"ps4-kit-sdl2/active"
    auto_fonts = all(path == sdk.parent/("ps4-kit-"+family)/"active" for path,family in
                     ((fonts,"freetype-rich"),(bzip2,"bzip2"),(png,"libpng"),(brotli,"brotli")))
    with tempfile.TemporaryDirectory(prefix="sdl2-ttf-",dir=work) as temporary:
        root=Path(temporary);trace=root/"trace.cmake";trace.write_text("add_link_options(-Wl,-t)\n")
        for mode in ("debug","release"):
            build=root/mode;pair=fonts/mode
            ft=pair/"freetype";hb=pair/"harfbuzz"
            bz=bzip2/mode;png_prefix=png/mode;br=brotli/mode
            for name,prefix in (("freetype",ft),("harfbuzz",hb),("bzip2",bz),("libpng",png_prefix),("brotli",br)):
                relative="share/"+name+"-artifacts.sha256"
                PACKAGE["verified_inventory"](prefix,{relative:PACKAGE["digest"](prefix/relative)})
            args=["cmake","-S",str(ROOT/"samples/ttf"),"-B",str(build),"-G","Ninja",
                  "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                  "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DCMAKE_PROJECT_INCLUDE="+str(trace),
                  "-DSDL2_PREFIX="+str(candidate/mode),"-DSDL_TTF_ARCHIVE="+str(archive),
                  "-DFREETYPE_PREFIX="+str(ft),"-DFREETYPE_HARFBUZZ_ROOT="+str(hb),
                  "-DFREETYPE_ZLIB_ROOT="+str(sdk),"-DFREETYPE_BZIP2_ROOT="+str(bz),
                  "-DFREETYPE_PNG_ROOT="+str(png_prefix),"-DFREETYPE_BROTLI_ROOT="+str(br)]
            if automatic:
                args = [arg for arg in args if not arg.startswith("-DSDL2_PREFIX=")]
            if auto_fonts:
                args = [arg for arg in args if not arg.startswith("-DFREETYPE_")]
            subprocess.run(args,check=True)
            for target in ("probe-c","probe-cpp"):
                result=subprocess.run(["cmake","--build",str(build),"--target",target,"--parallel","4"],
                                      capture_output=True,text=True)
                SDL["verify_trace"](result,candidate/mode/"lib/libSDL2.a",sdk)
                for lib in (ft/"lib/libfreetype.a",hb/"lib/libharfbuzz.a",bz/"lib/libbz2.a",
                            png_prefix/"lib/libpng16.a",br/"lib/libbrotlidec.a",
                            br/"lib/libbrotlicommon.a",sdk/"lib/libz.a"):
                    if str(lib) not in result.stdout:
                        raise ValueError("Archive non sélectionnée : "+str(lib))
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/target)],check=True)
            subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
            second=subprocess.check_output(["cmake","--build",str(build),"--parallel","4"],text=True)
            if "no work to do" not in second:
                raise ValueError("Cache TTF invalidé sans changement : "+second)
            print("PASS",mode,"TTF HarfBuzz/FreeType, C/C++, cache",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","candidate","archive","fonts","bzip2","png","brotli","workspace"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    try:
        qualify(args.sdk,args.candidate,args.archive,args.fonts,args.bzip2,args.png,args.brotli,args.workspace)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"SDL2_ttf refusé : {error}\n")
