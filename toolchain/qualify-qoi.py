#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier QOI et son décodeur mémoire borné, sans média externe."""
import os
from pathlib import Path
import runpy
import subprocess

TOOLS = Path(__file__).resolve().parent
QUALIFY = runpy.run_path(str(TOOLS / "qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    lock = (TOOLS / "orbis-runtime.lock").read_text().splitlines()
    major = next(l.split("=", 1)[1] for l in lock if l.startswith("LLVM_VERSION=")).split(".")[0]
    for name in ("c-test", "cxx-test"):
        binary = consumer / name
        symbols = subprocess.check_output([f"llvm-nm-{major}", "--defined-only", str(binary)], text=True)
        for symbol in ("qoi_encode", "qoi_decode", "ps4_kit_qoi_decode", "ps4_kit_qoi_release"):
            if not any(row.endswith(" " + symbol) for row in symbols.splitlines()):
                raise ValueError(f"Symbole lié absent : {symbol}")
        if mode != "host":
            subprocess.run(["python3", "-B", str(TOOLS / "check-oelf-dynamic.py"), str(binary)], check=True)
    if mode == "host":
        # Instrumenter également le décodeur et le contrôle de structure,
        # et pas seulement le consommateur. Petite image synthétique.
        binary = consumer / "sanitized"
        subprocess.run([f"clang-{major}", "-std=c99", "-g", "-UNDEBUG",
                        "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                        "-I"+str(prefix/"include"), str(TOOLS/"qoi/ps4kit_qoi.c"),
                        str(TOOLS/"test-qoi.c"), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], env=dict(os.environ,ASAN_OPTIONS="detect_leaks=1",
                                                UBSAN_OPTIONS="halt_on_error=1"), check=True)
    print(f"{mode}: métadonnées et symboles consommateurs vérifiés")


if __name__ == "__main__":
    QUALIFY("qoi", {"test.c":"test-qoi.c", "test.cpp":"test-qoi.c"},
            """cmake_minimum_required(VERSION 3.24)
project(qoi_check LANGUAGES C CXX)
find_package(qoi 1.0.0 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
add_executable(cxx-test test.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE qoi::qoi)
target_link_libraries(cxx-test PRIVATE qoi::qoi)
""", "qoi", ["-lqoi"], inspect=inspect)
