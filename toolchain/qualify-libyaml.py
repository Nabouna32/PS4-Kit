#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier LibYAML et préparer un seul candidat Debug/Release."""
from pathlib import Path
import runpy

QUALIFY = runpy.run_path(str(Path(__file__).with_name("qualify-static-provider.py")))["qualify"]

if __name__ == "__main__":
    QUALIFY("libyaml", {"test-libyaml.c":"test-libyaml.c", "test-libyaml.cpp":"test-libyaml.c"},
            """cmake_minimum_required(VERSION 3.24)
project(yaml_check LANGUAGES C CXX)
find_package(yaml 0.2.7 EXACT CONFIG REQUIRED)
add_executable(c-test test-libyaml.c)
add_executable(cxx-test test-libyaml.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE yaml)
target_link_libraries(cxx-test PRIVATE yaml)
""", "yaml-0.1", ["-lyaml"], cmake_package="yaml")
