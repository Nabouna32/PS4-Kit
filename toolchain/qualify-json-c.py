#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier json-c et préparer un seul candidat Debug/Release."""
from pathlib import Path
import runpy

QUALIFY = runpy.run_path(str(Path(__file__).with_name("qualify-static-provider.py")))["qualify"]

if __name__ == "__main__":
    QUALIFY("json-c", {"test-json-c.c":"test-json-c.c", "test-json-c.cpp":"test-json-c.c"},
            """cmake_minimum_required(VERSION 3.24)
project(json_c_check LANGUAGES C CXX)
find_package(json-c 0.19 EXACT CONFIG REQUIRED)
add_executable(c-test test-json-c.c)
add_executable(cxx-test test-json-c.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE json-c::json-c)
target_link_libraries(cxx-test PRIVATE json-c::json-c)
""", "json-c", ["-ljson-c"])
