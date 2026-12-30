#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
import runpy
from pathlib import Path
import subprocess
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("doctor.py")))


class DoctorTests(unittest.TestCase):
    def setUp(self):
        self.outputs = {
            "clang-23": "clang version 23.1.8 (release)",
            "clang++-23": "clang version 23.1.8 (release)",
            "ld.lld-23": "LLD 23.1.8 (GNU)",
            "llvm-ar-23": "LLVM version 23.1.8",
            "llvm-ranlib-23": "LLVM version 23.1.8",
            "llvm-readelf-23": "LLVM version 23.1.8",
            "python3": "Python 3.11.0", "cmake": "cmake version 3.24.0",
            "ninja": "1.12.1", "pkg-config": "2.3.0",
        }

    def check(self):
        entries = API["diagnose"]("23.1.8", lambda n: n if n in self.outputs else None,
                                 lambda n: self.outputs[n])
        return {entry["tool"]: entry["status"] for entry in entries}

    def test_versions(self):
        self.assertEqual(set(self.check().values()), {"ok"})
        self.outputs["clang-23"] = "clang version 23.1.80"
        self.outputs["ld.lld-23"] = "LLD 22.0.0"
        self.outputs["cmake"] = "cmake version 3.23.9"
        states = self.check()
        for name in ("clang-23", "ld.lld-23", "cmake"):
            self.assertEqual(states[name], "wrong_version")

    def test_missing_and_invalid(self):
        del self.outputs["llvm-ar-23"]
        self.outputs["llvm-ranlib-23"] = "invalid"
        self.outputs["clang++-23"] = "clang version 23.1.8-rc1"
        states = self.check()
        self.assertEqual(states["llvm-ar-23"], "missing")
        self.assertEqual(states["llvm-ranlib-23"], "unavailable")
        self.assertEqual(states["clang++-23"], "unavailable")

    def test_lock_and_bad_sdk(self):
        version, identity = API["required_llvm"](None)
        self.assertRegex(version, r"^[0-9]+[.][0-9]+[.][0-9]+$")
        self.assertIsNone(identity)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                API["required_llvm"](Path(tmp))
            result = subprocess.run([str(API["ROOT"] / "ps4-kit"), "doctor", tmp],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("Diagnostic impossible", result.stderr)

    def test_sdk_exact_version_and_integrity(self):
        verify = runpy.run_path(str(API["ROOT"] / "toolchain/verify-orbis-sdk.py"))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            version = root / "llvm-version.txt"
            version.write_text("22.1.2\n")
            manifest = root / "sdk-manifest.json"
            manifest.write_text(json.dumps({"schema_version": 2, "name": "PS4 Kit",
                                           "headers_lock_sha256": "a" * 64,
                                           "files": verify["inventory"](root)}))
            digest = hashlib.sha256(manifest.read_bytes()).hexdigest()
            self.assertEqual(API["required_llvm"](root), ("22.1.2", digest))
            version.write_text("23.1.8")
            with self.assertRaises(ValueError):
                API["required_llvm"](root)


if __name__ == "__main__":
    unittest.main()
