#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les deux variantes FlatBuffers depuis les commandes produites par info."""
import argparse
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess as sp
import tempfile

ROOT=Path(__file__).resolve().parents[1]
CMAKE="""cmake_minimum_required(VERSION 3.22)
project(flatbuffers_info CXX)
find_package(flatbuffers ${FB_VERSION} EXACT CONFIG REQUIRED)
add_executable(probe probe.cpp test-flatbuffers_generated.h)
target_link_libraries(probe PRIVATE flatbuffers::flatbuffers)
target_link_options(probe PRIVATE -Wl,-t)
target_compile_features(probe PRIVATE cxx_std_17)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/test-flatbuffers_generated.h"
 COMMAND flatbuffers::flatc --cpp --scoped-enums --cpp-std c++17 --gen-object-api -o "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/test-flatbuffers.fbs"
 DEPENDS flatbuffers::flatc "${CMAKE_CURRENT_SOURCE_DIR}/test-flatbuffers.fbs" VERBATIM)
target_include_directories(probe PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
"""


def checked(result):
    if result.returncode:
        raise ValueError(result.stdout[-5000:]+result.stderr[-5000:])
    if "libflatbuffers.a" in result.stdout or "libflatbuffers.so" in result.stdout:
        raise ValueError("Parser FlatBuffers hôte lié à la cible")


def verify(sdk,work):
    sdk,work=(p.absolute() for p in (sdk,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    def info(family,mode,kind):
        cmd=[str(ROOT/"ps4-kit"),"info",str(sdk),"--provider",family,"--json",kind,mode]
        return json.loads(sp.check_output(cmd,text=True))
    with tempfile.TemporaryDirectory(prefix="flatbuffers-info-",dir=work) as temp:
        path=Path(temp)
        for family,version in (("flatbuffers","26.12.11"),("flatbuffers-piers","23.3.3")):
            folder=path/family
            folder.mkdir()
            shutil.copyfile(ROOT/"toolchain/test-flatbuffers.cpp",folder/"probe.cpp")
            shutil.copyfile(ROOT/"toolchain/test-flatbuffers.fbs",folder/"test-flatbuffers.fbs")
            (folder/"CMakeLists.txt").write_text(CMAKE)
            for mode in ("debug","release"):
                cmake=info(family,mode,"--cmake-args")
                pc=info(family,mode,"--pkg-config-args")
                build=folder/mode
                sp.run(["cmake","-G","Ninja","-S",str(folder),"-B",str(build),
                    "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                    "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DFB_VERSION="+version,*cmake["args"]],check=True)
                checked(sp.run(["cmake","--build",str(build)],capture_output=True,text=True))
                flags=shlex.split(sp.check_output([*pc["args"],"--cflags","--libs","flatbuffers"],text=True))
                out=folder/(mode+"-pc")
                checked(sp.run([str(sdk/"bin/ps4-kit-c++"),"-std=c++17","-Wl,-t",
                    "-I"+str(build),*flags,str(folder/"probe.cpp"),"-o",str(out)],
                    env={**os.environ,"PS4_KIT_MODE":mode},capture_output=True,text=True))
                for artifact in (build/"probe",out):
                    sp.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(artifact)],check=True)
                if "no work to do" not in sp.check_output(["cmake","--build",str(build)],text=True):
                    raise ValueError("Build non incrémental")
                print("PASS",family,mode,"deux ELF CMake/PC sans parser hôte",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("workspace",type=Path)
    args=parser.parse_args()
    try:
        verify(args.sdk,args.workspace)
    except (OSError,ValueError,KeyError,sp.SubprocessError) as error:
        parser.exit(1,f"Consommateurs FlatBuffers refusés : {error}\n")
