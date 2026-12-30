#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("port-qualify.py")))
ROOT = API["ROOT"]


class PortCommandTests(unittest.TestCase):
    def invoke(self, *args):
        return subprocess.run([str(ROOT / "ps4-kit"), "port", *map(str, args)],
                              capture_output=True, text=True, cwd=ROOT)

    def test_public_help(self):
        for name in ("glm", "tomlplusplus", "xiph", *API["PROVIDERS"]):
            self.assertIn(name, self.invoke("--help").stdout)
            result = self.invoke(name, "--help")
            self.assertEqual(result.returncode, 0, result.stderr)
            if name in API["PROVIDERS"]:
                for flag in ("--sdk", "--archive", "--output"):
                    self.assertIn(flag, result.stdout)
        self.assertEqual(self.invoke("unknown").returncode, 2)

    def test_guard_and_recipe_mapping(self):
        for name in API["PROVIDERS"]:
            invocation = API["command"](name, Path("/sdk"), Path("/source archive"), Path("/build/candidate"))
            self.assertEqual(invocation[3:9],
                             ["--kit-build", "--dest", "/build", "--peak-bytes", "1000000000", "--"])
            self.assertEqual(invocation[-4:],
                             [str(ROOT / "toolchain" / f"qualify-{name}.py"),
                              "/sdk", "/source archive", "/build/candidate"])
        with self.assertRaises(ValueError):
            API["command"]("../unexpected", Path("/sdk"), Path("/source"), Path("/build/candidate"))

    def test_refuse_unsafe_output_before_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            sdk = root / "sdk"
            sdk.mkdir()
            archive = root / "source"
            archive.write_text("invalid archive")
            existing = root / "existing"
            existing.mkdir()
            marker = existing / "keep"
            marker.write_text("unchanged")
            redirect = root / "redirect"
            redirect.symlink_to(sdk, target_is_directory=True)
            other_sdk = root / "other-sdk"
            other_sdk.mkdir()
            (other_sdk / "sdk-manifest.json").write_text("{}")
            for output in (sdk / "candidate", existing, redirect / "candidate",
                           root / "missing" / "candidate", other_sdk / "candidate"):
                result = self.invoke("libyaml", "--sdk", sdk, "--archive", archive, "--output", output)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertIn("hors SDK", result.stderr)
            self.assertFalse((sdk / "candidate").exists())
            self.assertEqual(marker.read_text(), "unchanged")
            result = subprocess.run(["python3", "-B", str(ROOT / "toolchain/qualify-libyaml.py"),
                                     str(sdk), str(archive), str(sdk / "candidate")],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 2, result.stderr)
            self.assertFalse((sdk / "candidate").exists())


if __name__ == "__main__":
    unittest.main()
