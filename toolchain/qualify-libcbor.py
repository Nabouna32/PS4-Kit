#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier libcbor statique dans les trois profils."""
import os
from pathlib import Path
import runpy
import subprocess

TOOLS = Path(__file__).resolve().parent
QUALIFY = runpy.run_path(str(TOOLS / "qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    env = dict(os.environ, PKG_CONFIG_LIBDIR=str(prefix / "lib/pkgconfig"))
    for name in ("PKG_CONFIG_PATH", "PKG_CONFIG_SYSROOT_DIR"):
        env.pop(name, None)
    if subprocess.check_output(["pkg-config", "--modversion", "libcbor"],
                               env=env, text=True).strip() != "0.15.2":
        raise ValueError("Version libcbor différente")
    lock = (TOOLS / "orbis-runtime.lock").read_text().splitlines()
    major = next(l.split("=", 1)[1] for l in lock if l.startswith("LLVM_VERSION=")).split(".")[0]
    for name in ("c-test", "cxx-test"):
        binary = consumer / name
        symbols = subprocess.check_output([f"llvm-nm-{major}", "--defined-only", str(binary)], text=True)
        for symbol in ("cbor_load", "cbor_serialize", "cbor_copy"):
            if not any(row.endswith(" " + symbol) for row in symbols.splitlines()):
                raise ValueError(f"Symbole lié absent : {symbol}")
        if mode != "host":
            subprocess.run(["python3", "-B", str(TOOLS / "check-oelf-dynamic.py"), str(binary)], check=True)
    print(f"{mode}: métadonnées et symboles consommateurs vérifiés")


if __name__ == "__main__":
    QUALIFY("libcbor", {"test.c":"test-libcbor.c", "test.cpp":"test-libcbor.c"},
            """cmake_minimum_required(VERSION 3.24)
project(libcbor_check LANGUAGES C CXX)
find_package(libcbor 0.15.2 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
add_executable(cxx-test test.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE libcbor::libcbor)
target_link_libraries(cxx-test PRIVATE libcbor::libcbor)
""", "libcbor", ["-lcbor"], inspect=inspect)
