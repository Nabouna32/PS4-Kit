#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier le fournisseur statique libmodplug C/C++ et sa fermeture pkg-config."""
import os
from pathlib import Path
import runpy
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
QUALIFY=runpy.run_path(str(ROOT/"toolchain/qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    env=dict(os.environ, PKG_CONFIG_LIBDIR=str(prefix/"lib/pkgconfig"))
    for key in ("PKG_CONFIG_PATH","PKG_CONFIG_SYSROOT_DIR"):
        env.pop(key,None)
    flags=subprocess.check_output(["pkg-config","--static","--cflags","--libs","libmodplug"],
                                  env=env,text=True).split()
    if mode=="host":
        major=next(x.split("=",1)[1] for x in (ROOT/"toolchain/orbis-runtime.lock").read_text().splitlines()
                   if x.startswith("LLVM_VERSION=")).split(".")[0]
        compiler="clang-"+major
        assert "-lstdc++" in flags and "-lc++" not in flags
    else:
        env["PS4_KIT_MODE"]=mode
        compiler=str(Path(sys.argv[1])/"bin/ps4-kit-cc")
        assert "-lc++" in flags and "-lc++abi" in flags and "-lstdc++" not in flags
    assert "-lm" in flags
    output=consumer/"pc-c-test"
    subprocess.run([compiler,"-UNDEBUG",str(ROOT/"toolchain/test-libmodplug.c"),*flags,"-o",str(output)],
                   env=env,check=True)
    if mode=="host":
        subprocess.run([str(output)],check=True)
    print("PASS pkg-config C",mode,flush=True)


if __name__=="__main__":
    QUALIFY("libmodplug", {"test-libmodplug.c":"test-libmodplug.c","test-libmodplug.cpp":"test-libmodplug.c"},
            """cmake_minimum_required(VERSION 3.24)
project(modplug_check LANGUAGES C CXX)
find_package(ModPlug 0.8.9.2 EXACT CONFIG REQUIRED)
add_executable(c-test test-libmodplug.c)
add_executable(cxx-test test-libmodplug.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE ModPlug::modplug)
target_link_libraries(cxx-test PRIVATE ModPlug::modplug)
""", "libmodplug", ["-lmodplug","-lm"], cmake_package="ModPlug", inspect=inspect)
