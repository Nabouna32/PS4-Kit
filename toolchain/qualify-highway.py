#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier Highway statique SSE4 sans générer les autres cibles SIMD."""
from pathlib import Path
import hashlib
import re
import runpy
import subprocess

ROOT = Path(__file__).resolve().parents[1]
QUALIFY = runpy.run_path(str(ROOT / "toolchain/qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    lock = (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines()
    major = next(line.split("=", 1)[1] for line in lock if line.startswith("LLVM_VERSION=")).split(".")[0]
    paths = (prefix/"lib/libhwy.a", consumer/"cxx17-test", consumer/"cxx20-test")
    for path in paths:
        symbols = subprocess.check_output([f"llvm-nm-{major}", "-C", "--defined-only", path], text=True)
        if re.search(r"::N_(?:AVX2|AVX3|AVX10|AVX512)", symbols):
            raise ValueError(f"Cible SIMD non Jaguar : {path.name}")
        asm = subprocess.check_output([f"llvm-objdump-{major}", "-d", "--no-show-raw-insn", path], text=True)
        # Contrôle complémentaire borné : le masque statique du témoin et
        # le compilateur btver2 restent les gardes principales.
        if re.search(r"(?im)^[ \t]*[0-9a-f]+:[ \t]+(?:vfm(?:add|sub)|vfnm|vpermd|vgather|vpbroadcast|vperm2i128|vextracti128|vinserti128|pdep|pext|mulx|rorx|sarx|shlx|shrx|bzhi)\w*\b", asm) or re.search(r"%zmm[0-9]+|%k[0-7]\b", asm):
            raise ValueError(f"Instruction hors Jaguar détectée : {path.name}")
        if path.name.startswith("cxx") and not re.search(r"\b(?:v?paddusb)\b", asm):
            raise ValueError("Le témoin n'utilise pas l'addition saturée SIMD")
        with path.open("rb") as stream:
            print(mode, path.name, path.stat().st_size, hashlib.file_digest(stream, "sha256").hexdigest())


if __name__ == "__main__":
    QUALIFY("highway", {"test.cpp": "test-highway.cpp"},
            """cmake_minimum_required(VERSION 3.24)
project(highway_check LANGUAGES CXX)
find_package(hwy 1.4.0 EXACT CONFIG REQUIRED)
foreach(std 17 20)
  add_executable(cxx${std}-test test.cpp)
  set_target_properties(cxx${std}-test PROPERTIES CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON)
  target_compile_options(cxx${std}-test PRIVATE -march=btver2 -Wall -Wextra -Werror)
  target_link_libraries(cxx${std}-test PRIVATE hwy::hwy)
endforeach()
""", "libhwy", ["-lhwy"], cmake_package="hwy",
            host_executables=("cxx17-test", "cxx20-test"), inspect=inspect)
