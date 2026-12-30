#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier Libconfig et préparer un seul candidat Debug/Release."""
from pathlib import Path
import runpy

QUALIFY = runpy.run_path(str(Path(__file__).with_name("qualify-static-provider.py")))["qualify"]

if __name__ == "__main__":
    QUALIFY("libconfig", {"test-libconfig.c":"test-libconfig.c", "test-libconfig.cpp":"test-libconfig.cpp"},
            """cmake_minimum_required(VERSION 3.24)
project(libconfig_check LANGUAGES C CXX)
find_package(libconfig 1.8.3 EXACT CONFIG REQUIRED)
add_executable(c-test test-libconfig.c)
add_executable(cxx-test test-libconfig.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE libconfig::config)
target_link_libraries(cxx-test PRIVATE libconfig::config++)
""", "libconfig++", ["-lconfig++", "-lconfig"])
