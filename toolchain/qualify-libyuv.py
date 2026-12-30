#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier la conversion d'images synthétiques avec le fournisseur statique."""
from pathlib import Path
import os
import runpy
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
QUALIFY = runpy.run_path(str(ROOT / "toolchain/qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    lock = (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines()
    major = next(line.split("=", 1)[1] for line in lock if line.startswith("LLVM_VERSION=")).split(".")[0]
    archive = prefix / "lib/libyuv.a"
    symbols = subprocess.check_output([f"llvm-nm-{major}", "--defined-only", str(archive)], text=True)
    for symbol in ("I420ToNV12", "NV12ToI420", "P010ToNV12", "NV12ToARGB", "I420Scale", "I420Rotate",
                   "NV12ToARGBRow_SSSE3"):
        if not any(line.split()[-1:] == [symbol] for line in symbols.splitlines()):
            raise ValueError(f"Symbole libyuv absent : {symbol}")
    # L'API JPEG n'est pas revendiquée par ce profil.
    undefined = subprocess.check_output([f"llvm-nm-{major}", "--undefined-only", str(archive)], text=True)
    if any(line.split()[-1:] and line.split()[-1].startswith("jpeg_") for line in undefined.splitlines()):
        raise ValueError("Dépendance JPEG inattendue")
    if mode != "host":
        fself = os.environ.get("CREATE_FSELF")
        # Le SDK est celui validé par le point d'entrée de qualification.
        sdk = str(Path(sys.argv[1]).absolute())
        if not fself:
            print(f"{mode}: ELF lié, OELF non inspecté (CREATE_FSELF non fourni)")
            return
        subprocess.run(["python3", "-B", str(ROOT / "toolchain/verify-orbis-sdk.py"), "--output", sdk], check=True)
        for name in ("c-test", "cxx17-test", "cxx20-test"):
            binary = consumer / name
            env = dict(os.environ, OO_PS4_TOOLCHAIN=sdk)
            subprocess.run([fself, f"-in={binary}", f"-out={binary}.oelf", "--eboot",
                            f"{binary}.eboot", "--paid", "0x3800000000000055"], env=env, check=True,
                           stdout=subprocess.DEVNULL)
            subprocess.run(["cmake", f"-DOELF={binary}.oelf", "-P", f"{sdk}/cmake/check-oelf.cmake"], check=True)


if __name__ == "__main__":
    QUALIFY("libyuv", {"test.c": "test-libyuv.c", "test.cpp": "test-libyuv.c"},
            """cmake_minimum_required(VERSION 3.24)
project(libyuv_check LANGUAGES C CXX)
find_package(libyuv 2000 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
set_target_properties(c-test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_link_libraries(c-test PRIVATE libyuv::yuv)
foreach(std 17 20)
  add_executable(cxx${std}-test test.cpp)
  set_target_properties(cxx${std}-test PROPERTIES CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON)
  target_link_libraries(cxx${std}-test PRIVATE libyuv::yuv)
endforeach()
""", "libyuv", ["-lyuv"], cmake_package="libyuv",
            host_executables=("c-test", "cxx17-test", "cxx20-test"), inspect=inspect)
