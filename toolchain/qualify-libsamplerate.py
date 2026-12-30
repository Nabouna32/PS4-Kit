#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier Libsamplerate et préparer un seul candidat Debug/Release."""
from pathlib import Path
import runpy

QUALIFY = runpy.run_path(str(Path(__file__).with_name("qualify-static-provider.py")))["qualify"]

if __name__ == "__main__":
    QUALIFY("libsamplerate", {"test-libsamplerate.c":"test-libsamplerate.c", "test-libsamplerate.cpp":"test-libsamplerate.c"},
            """cmake_minimum_required(VERSION 3.24)
project(samplerate_check LANGUAGES C CXX)
find_package(SampleRate 0.2.2 EXACT CONFIG REQUIRED)
add_executable(c-test test-libsamplerate.c)
add_executable(cxx-test test-libsamplerate.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE SampleRate::samplerate)
target_link_libraries(cxx-test PRIVATE SampleRate::samplerate)
""", "samplerate", ["-lsamplerate"], cmake_package="SampleRate")
