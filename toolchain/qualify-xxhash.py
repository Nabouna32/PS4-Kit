#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier xxHash statique dans les profils hôte, Debug et Release."""
from pathlib import Path
import runpy

QUALIFY = runpy.run_path(str(Path(__file__).with_name("qualify-static-provider.py")))["qualify"]

if __name__ == "__main__":
    QUALIFY("xxhash", {"test-xxhash.c": "test-xxhash.c", "test-xxhash.cpp": "test-xxhash.c"},
            """cmake_minimum_required(VERSION 3.24)
project(xxhash_check LANGUAGES C CXX)
find_package(xxHash 0.8.4 EXACT CONFIG REQUIRED)
add_executable(c-test test-xxhash.c)
add_executable(cxx-test test-xxhash.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE xxHash::xxhash)
target_link_libraries(cxx-test PRIVATE xxHash::xxhash)
""", "libxxhash", ["-lxxhash"], cmake_package="xxHash")
