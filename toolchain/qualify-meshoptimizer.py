#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier meshoptimizer sur un maillage synthétique et le profil Jaguar."""
from pathlib import Path
import re
import runpy
import subprocess

ROOT = Path(__file__).resolve().parents[1]
QUALIFY = runpy.run_path(str(ROOT / "toolchain/qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    runtime = (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines()
    major = next(line.rsplit("=", 1)[1] for line in runtime if line.startswith("LLVM_VERSION=")).split(".")[0]
    archive = prefix / "lib/libmeshoptimizer.a"
    asm = subprocess.check_output([f"llvm-objdump-{major}", "-d", "--no-show-raw-insn", archive], text=True)
    if re.search(r"(?im)^[ \t]*[0-9a-f]+:[ \t]+(?:vfm(?:add|sub)|vfnm|vpermd|vgather|vpbroadcast|vperm2i128|vextracti128|vinserti128|pdep|pext|mulx|rorx|sarx|shlx|shrx|bzhi)\w*\b", asm) or re.search(r"%zmm[0-9]+|%k[0-7]\b", asm):
        raise ValueError("Instruction hors Jaguar détectée")
    for name in ("c-test", "cxx-test"):
        binary = consumer / name
        symbols = subprocess.check_output([f"llvm-nm-{major}", "--defined-only", binary], text=True)
        for symbol in ("meshopt_generateVertexRemap", "meshopt_optimizeVertexCache", "meshopt_decodeVertexBuffer", "meshopt_decodeIndexBuffer"):
            if not any(row.endswith(" " + symbol) for row in symbols.splitlines()):
                raise ValueError(f"Symbole lié absent : {symbol}")
        if mode != "host":
            subprocess.run(["python3", "-B", str(ROOT / "toolchain/check-oelf-dynamic.py"), str(binary)], check=True)
    print(mode, "archive et symboles consommateurs vérifiés", flush=True)


if __name__ == "__main__":
    QUALIFY("meshoptimizer", {"test.c":"test-meshoptimizer.c", "test.cpp":"test-meshoptimizer.c"},
            """cmake_minimum_required(VERSION 3.24)
project(meshoptimizer_check LANGUAGES C CXX)
find_package(meshoptimizer 1.3 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
add_executable(cxx-test test.cpp)
set_target_properties(cxx-test PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(c-test PRIVATE -march=btver2 -Wall -Wextra -Werror)
target_compile_options(cxx-test PRIVATE -march=btver2 -Wall -Wextra -Werror)
target_link_libraries(c-test PRIVATE meshoptimizer::meshoptimizer)
target_link_libraries(cxx-test PRIVATE meshoptimizer::meshoptimizer)
""", "meshoptimizer", ["-lmeshoptimizer", "-lm"], inspect=inspect)
