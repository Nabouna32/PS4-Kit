#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check LLVM selection using CMake fixtures, not a complete PS4 SDK."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

TOOLCHAIN = Path(__file__).with_name("ps4-kit-toolchain.cmake").resolve()


class CompilerSelectionTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="kit-compiler-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.base = self.root / "openorbis"
        (self.base / "cmake").mkdir(parents=True)
        # Isolate compiler selection from the unavailable PacBrew link setup.
        (self.base / "cmake/ps4.cmake").write_text(
            "set(CMAKE_SYSTEM_NAME Generic)\n"
            "set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)\n")
        self.env = os.environ.copy()
        for key in ("CLANG_VER", "CC", "CXX", "CFLAGS", "CXXFLAGS",
                    "LDFLAGS", "CMAKE_TOOLCHAIN_FILE"):
            self.env.pop(key, None)
        self.env.update(OPENORBIS=str(self.base),
                        PS4_SYSROOT=str(self.root / "sysroot"))
        header = self.root / "sysroot/libc-overlay/bits/stat.h"
        header.parent.mkdir(parents=True)
        header.write_text("struct stat { uint16_t st_mode; };")
        self.source = self.root / "src"
        self.source.mkdir()
        (self.source / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 3.20)\n"
            "project(CompilerSelection LANGUAGES C CXX)\n"
            "add_library(selection STATIC c.c cpp.cpp)\n")
        (self.source / "c.c").write_text(
            '_Static_assert(__clang_major__ == 22, "wrong C compiler");\n'
            "int c(void) { return 0; }\n")
        (self.source / "cpp.cpp").write_text(
            'static_assert(__clang_major__ == 22, "wrong C++ compiler");\n'
            "int cpp() { return 0; }\n")

    def command(self, *args, error=None):
        proc = subprocess.run(args, cwd=self.root, env=self.env,
                              capture_output=True, text=True, timeout=60)
        log = proc.stdout + proc.stderr
        if error is None:
            self.assertEqual(proc.returncode, 0, log)
        else:
            self.assertNotEqual(proc.returncode, 0, log)
            self.assertIn(error, log)
        return log

    def configure(self, *args, error=None):
        return self.command(
            "cmake", "-G", "Ninja", "-S", str(self.source),
            "-B", str(self.root / "build"),
            "-DCMAKE_TOOLCHAIN_FILE=" + str(TOOLCHAIN), *args, error=error)

    def verify_build(self):
        self.command("cmake", "--build", str(self.root / "build"))
        objects = sorted((self.root / "build").rglob("*.obj"))
        self.assertEqual(len(objects), 2)
        for obj in objects:
            header = self.command("llvm-readelf-22", "-h", str(obj))
            self.assertIn("FreeBSD", header)
            self.assertIn("REL (Relocatable file)", header)

    def test_environment_compiler_build(self):
        self.env["CLANG_VER"] = "22"
        self.configure()
        self.verify_build()

    def test_cmake_compiler_build_and_cached_change_rejected(self):
        self.configure("-DCLANG_VER=22")
        self.verify_build()
        self.configure("-DCLANG_VER=21", error="CLANG_VER changed")

    def test_conflicting_versions_rejected(self):
        self.env["CLANG_VER"] = "22"
        self.configure("-DCLANG_VER=21", error="Conflicting CLANG_VER")

    def test_invalid_version_rejected(self):
        self.configure("-DCLANG_VER=22.1.2",
                       error="CLANG_VER must be a positive LLVM major version")

    def test_old_compiler_cache_rejected(self):
        self.configure("-DCLANG_VER=22", "-DPS4_MODERN_CC=/bin/false",
                       error="Cached compiler does not match CLANG_VER")

    def test_default_build(self):
        self.configure()
        self.verify_build()

    def test_retired_compiler(self):
        self.configure("-DCLANG_VER=21", error="PS4 Kit exige LLVM 22")

    def test_retired_sysroot(self):
        (self.root / "sysroot/libc-overlay/bits/stat.h").write_text("mode_t st_mode;")
        self.configure(error="avec le bon agencement de struct stat")


if __name__ == "__main__":
    for executable in ("cmake", "ninja", "clang-22", "clang++-22", "llvm-readelf-22"):
        if not shutil.which(executable):
            raise SystemExit(f"Required fixture tool missing: {executable}")
    unittest.main()
