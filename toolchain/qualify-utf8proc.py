#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier utf8proc statique, Unicode 18 et métadonnées relocalisables."""
import os
from pathlib import Path
import runpy
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "toolchain"
QUALIFY = runpy.run_path(str(TOOLS / "qualify-static-provider.py"))["qualify"]


def inspect(mode, prefix, consumer):
    env = dict(os.environ, PKG_CONFIG_LIBDIR=str(prefix / "lib/pkgconfig"))
    for name in ("PKG_CONFIG_PATH", "PKG_CONFIG_SYSROOT_DIR"):
        env.pop(name, None)
    flags = subprocess.check_output(["pkg-config", "--cflags", "libutf8proc"],
                                    env=env, text=True).split()
    if ([Path(f[2:]).resolve() for f in flags if f.startswith("-I")] != [prefix / "include"]
            or "-DUTF8PROC_STATIC" not in flags or "-DUTF8PROC_EXPORTS" in flags):
        raise ValueError("Métadonnées consommateur statique différentes")
    version = subprocess.check_output(["pkg-config", "--modversion", "libutf8proc"],
                                      env=env, text=True).strip()
    if version != "2.12.0":
        raise ValueError("Version pkg-config différente")
    lock = (TOOLS / "orbis-runtime.lock").read_text().splitlines()
    major = next(l.split("=", 1)[1] for l in lock if l.startswith("LLVM_VERSION=")).split(".")[0]
    for name in ("c-test", "cxx-test"):
        binary = consumer / name
        symbols = subprocess.check_output([f"llvm-nm-{major}", "--defined-only", str(binary)], text=True)
        for symbol in ("utf8proc_map", "utf8proc_free", "utf8proc_grapheme_break_stateful"):
            if not any(row.endswith(" " + symbol) for row in symbols.splitlines()):
                raise ValueError(f"Symbole lié absent : {symbol}")
        if mode != "host":
            subprocess.run(["python3", "-B", str(TOOLS / "check-oelf-dynamic.py"), str(binary)], check=True)
    print(f"{mode}: métadonnées CMake/pkg-config et symboles consommateurs vérifiés")


if __name__ == "__main__":
    QUALIFY("utf8proc", {"test.c":"test-utf8proc.c", "test.cpp":"test-utf8proc.c"},
            """cmake_minimum_required(VERSION 3.24)
project(utf8proc_check LANGUAGES C CXX)
find_package(utf8proc 2.12.0 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
add_executable(cxx-test test.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE utf8proc::utf8proc)
target_link_libraries(cxx-test PRIVATE utf8proc::utf8proc)
""", "libutf8proc", ["-lutf8proc"], inspect=inspect)
