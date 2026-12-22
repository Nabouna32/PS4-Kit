#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contrôler le compilateur de l’export réel."""
import sys
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

TOOLCHAIN = Path(sys.argv.pop(1)).resolve() / "cmake/ps4-kit.cmake"


class CompilerSelectionTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="kit-compiler-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.env = os.environ.copy()
        for key in ("CLANG_VER", "CC", "CXX", "CFLAGS", "CXXFLAGS",
                    "LDFLAGS", "CMAKE_TOOLCHAIN_FILE"):
            self.env.pop(key, None)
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

    def test_default_build(self):
        self.configure()
        self.verify_build()
        self.configure("-DCLANG_VER=21", error="LLVM 22")

    def test_environment(self):
        self.env["CLANG_VER"] = "21"
        self.configure(error="LLVM 22")

    def test_manifest(self):
        self.configure("-DPS4_KIT_EXPECTED_MANIFEST_SHA256=invalid", error="manifest")

    def test_cached_compiler(self):
        self.configure("-D_kit_cc=/bin/false", error="LLVM 22")


if __name__ == "__main__":
    for executable in ("cmake", "ninja", "clang-22", "clang++-22", "llvm-readelf-22"):
        if not shutil.which(executable):
            raise SystemExit(f"Required fixture tool missing: {executable}")
    unittest.main()
