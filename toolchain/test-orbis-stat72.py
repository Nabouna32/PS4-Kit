#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile ABI assertions through each supported SDK header search order."""
import argparse
import json
from pathlib import Path
import subprocess

SOURCE = """
#include <stdint.h>
#include <stddef.h>
#include <sys/stat.h>
#ifndef __cplusplus
#define static_assert _Static_assert
#endif
static_assert(sizeof(struct stat) == 120, "stat");
static_assert(sizeof(((struct stat*)0)->st_mode) == 2, "st_mode");
static_assert(sizeof(((struct stat*)0)->st_size) == 8, "st_size");
static_assert(__builtin_offsetof(struct stat, st_size) == 72, "size");
static_assert(__builtin_offsetof(struct stat, st_blocks) == 80, "blocks");
static_assert(sizeof(mode_t) == 4, "mode_t argument");
static_assert(sizeof(wchar_t) == 2, "wchar_t");
"""


def check(root):
    manifest = json.loads((root / "sdk-manifest.json").read_text())
    if manifest.get("stat_abi") != "orbis-stat72":
        raise ValueError("Missing or incompatible stat ABI")
    subprocess.run(["python3", "-B", root / "bin/verify-orbis-sdk.py"], check=True)
    for lang in ("c", "c++"):
        for first in ("libc-overlay", "include"):
            second = "include" if first == "libc-overlay" else "libc-overlay"
            subprocess.run(["clang-22", "--target=x86_64-pc-freebsd12-elf",
                            "--sysroot=" + str(root), "-fshort-wchar", "-D_GNU_SOURCE",
                            "-D__ORBIS__", "-isystem", root / first, "-isystem", root / second,
                            "-x", lang, "-fsyntax-only", "-"], input=SOURCE, text=True, check=True)
    print("stat72: C/C++ x 2 include orders PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    check(parser.parse_args().sdk.resolve())
