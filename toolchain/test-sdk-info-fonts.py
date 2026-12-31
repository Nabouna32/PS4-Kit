#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les consommateurs de polices à partir de la fermeture info finale."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess as sp
import tempfile

ROOT=Path(__file__).resolve().parents[1]
CHECK=runpy.run_path(str(ROOT/"toolchain/test-sdk-info-consumers.py"))["check_trace"]
CMAKE="""cmake_minimum_required(VERSION 3.22)
project(kit_font_info C)
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED)
find_package(harfbuzz 15.2.0 EXACT CONFIG REQUIRED COMPONENTS vector raster subset)
add_executable(fonts fonts.c)
target_link_libraries(fonts PRIVATE Freetype::Freetype harfbuzz::vector harfbuzz::raster harfbuzz::subset)
target_link_options(fonts PRIVATE -Wl,-t)
"""


def verify(sdk,work):
    sdk,work=(p.absolute() for p in (sdk,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,1_000_000_000)
    def info(mode,kind):
        return json.loads(sp.check_output([str(ROOT/"ps4-kit"),"info",str(sdk),
            "--provider","freetype-rich","--json",kind,mode],text=True))
    with tempfile.TemporaryDirectory(prefix="sdk-font-info-",dir=work) as temp:
        path=Path(temp)
        (path/"fonts.c").write_bytes((ROOT/"toolchain/test-harfbuzz.c").read_bytes())
        (path/"CMakeLists.txt").write_text(CMAKE)
        for mode in ("debug","release"):
            def package(family):
                return sdk.parent/("ps4-kit-"+family)/"active"/mode
            pair=package("freetype-rich")
            archives=[pair/"freetype/lib/libfreetype.a",sdk/"lib/libz.a",
                      package("bzip2")/"lib/libbz2.a",package("libpng")/"lib/libpng16.a",
                      package("brotli")/"lib/libbrotlidec.a",package("brotli")/"lib/libbrotlicommon.a"]
            archives.extend(pair/"harfbuzz/lib"/("lib"+module+".a")
                            for module in ("harfbuzz","harfbuzz-raster","harfbuzz-vector","harfbuzz-subset"))
            cmake=info(mode,"--cmake-args")
            pc=info(mode,"--pkg-config-args")
            assert "-Dharfbuzz_DIR="+str(pair/"freetype/lib/cmake/harfbuzz") in cmake["args"]
            assert not any(str(pair/"harfbuzz/lib/cmake") in arg for arg in cmake["args"])
            build=path/(mode+"-cmake")
            sp.run(["cmake","-G","Ninja","-S",str(path),"-B",str(build),
                    "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                    "-DCMAKE_BUILD_TYPE="+mode.capitalize(),*cmake["args"]],check=True)
            CHECK(sp.run(["cmake","--build",str(build)],capture_output=True,text=True),archives)
            flags=shlex.split(sp.check_output([*pc["args"],"--cflags","--libs","freetype2",
                "harfbuzz-vector","harfbuzz-raster","harfbuzz-subset"],text=True))
            env={**os.environ,"PS4_KIT_MODE":mode}
            out=path/(mode+"-pc")
            CHECK(sp.run([str(sdk/"bin/ps4-kit-cc"),"-std=c17",str(path/"fonts.c"),
                          "-Wl,-t","-Wl,--start-group",*flags,"-Wl,--end-group","-o",str(out)],
                         capture_output=True,text=True,env=env),archives)
            for artifact in (build/"fonts",out):
                sp.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(artifact)],check=True)
            if "no work to do" not in sp.check_output(["cmake","--build",str(build)],text=True):
                raise ValueError("Build non incrémental")
            print("PASS",mode,"deux ELF de polices via arguments info, dix archives exactes",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("workspace",type=Path)
    args=parser.parse_args()
    try:
        verify(args.sdk,args.workspace)
    except (OSError,ValueError,KeyError,sp.SubprocessError) as error:
        parser.exit(1,f"Consommateurs polices refusés : {error}\n")
