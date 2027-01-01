#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("new-app.py")))


class NewAppTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()

    def test_create(self):
        target = self.root / "application"
        self.assertEqual(API["create"]("Media-App", target), target)
        self.assertEqual({p.name for p in target.iterdir()},
                         {"CMakeLists.txt", "CMakePresets.json", "main.cpp", "message.c",
                          ".gitignore", "README.md", "LICENSE"})
        preset_file = json.loads((target / "CMakePresets.json").read_text())
        presets = preset_file["configurePresets"]
        self.assertEqual(preset_file["buildPresets"], [
            {"name": mode, "configurePreset": mode} for mode in ("debug", "release")])
        self.assertEqual([x["name"] for x in presets], ["debug", "release"])
        self.assertEqual([x["binaryDir"] for x in presets],
                         ["${sourceDir}/build/debug", "${sourceDir}/build/release"])
        self.assertIn("$env{PS4_KIT_SDK}", presets[0]["toolchainFile"])
        self.assertIn("OUTPUT_NAME Media-App", (target / "CMakeLists.txt").read_text())
        self.assertEqual((target / "LICENSE").read_bytes(), (API["ROOT"] / "LICENSE").read_bytes())
        self.assertFalse((target / "build").exists())

    def test_single_language(self):
        for language, filename, cmake_language, standard in (
            ("c", "main.c", "C", "c_std_11"), ("cpp", "main.cpp", "CXX", "cxx_std_17")
        ):
            target = self.root / language
            API["create"]("Single", target, language)
            self.assertEqual({p.name for p in target.iterdir()},
                             {"CMakeLists.txt", "CMakePresets.json", filename,
                              ".gitignore", "README.md", "LICENSE"})
            cmake=(target/"CMakeLists.txt").read_text()
            self.assertIn(f"LANGUAGES {cmake_language})",cmake)
            self.assertIn(f"add_executable(ps4_app {filename})",cmake)
            self.assertIn(f"PRIVATE {standard})",cmake)
        invalid=self.root/"invalid"
        with self.assertRaises(ValueError):
            API["create"]("Invalid",invalid,"rust")
        self.assertFalse(invalid.exists())

    def test_refuse_existing_and_invalid(self):
        target = self.root / "application"
        target.mkdir()
        (target / "private.txt").write_text("unchanged")
        with self.assertRaises(ValueError):
            API["create"]("App", target)
        self.assertEqual((target / "private.txt").read_text(), "unchanged")
        for name in ("/bad", "bad name", "bad;name", "1start", ""):
            with self.assertRaises(ValueError):
                API["create"](name, self.root / "new")
        self.assertFalse((self.root / "new").exists())

    def test_refuse_redirect_and_sdk(self):
        target = self.root / "real"
        target.mkdir()
        redirect = self.root / "redirect"
        redirect.symlink_to(target, target_is_directory=True)
        for directory in (redirect, redirect / "app", self.root / "missing/app"):
            with self.assertRaises(ValueError):
                API["create"]("App", directory)
        (target / "sdk-manifest.json").write_text("{}")
        with self.assertRaises(ValueError):
            API["create"]("App", target / "app")
        self.assertFalse((target / "app").exists())


if __name__ == "__main__":
    unittest.main()
