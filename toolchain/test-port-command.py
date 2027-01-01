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
        for name in ("glm", "tomlplusplus", "earcut", "xiph", *API["PROVIDERS"]):
            self.assertIn(name, self.invoke("--help").stdout)
            result = self.invoke(name, "--help")
            self.assertEqual(result.returncode, 0, result.stderr)
            if name in ("glm", "tomlplusplus", "earcut"):
                self.assertIn("--check-only", result.stdout)
            if name in API["PROVIDERS"]:
                for flag in ("--sdk", "--archive", "--output", "--check-only"):
                    self.assertIn(flag, result.stdout)
        self.assertEqual(self.invoke("unknown").returncode, 2)

    def test_ffmpeg_cache_entrypoint(self):
        self.assertIn("ffmpeg-rich",self.invoke("--help").stdout)
        result=self.invoke("ffmpeg-rich","--help")
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn("--ensure",result.stdout)
        self.assertIn("--fself",result.stdout)
        self.assertIn("libcurl-8-22",self.invoke("--help").stdout)
        result=self.invoke("libcurl-8-22","--help")
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn("--ensure",result.stdout)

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

    def simulated_preflight(self, current, neighbor=None, sdk_version="23.1.8"):
        names = ("clang-23", "llvm-nm-23")
        initial = {"PATH": "/usr/bin", "KEEP": "unchanged"}

        def which(name, path=None):
            return path.split(":", 1)[0] + "/" + name

        def diagnose(version, which):
            self.assertEqual(version, "23.1.8")
            selected = which("clang-23").startswith("/verified/")
            states = neighbor if selected else current
            return [{"tool": name, "status": state} for name, state in states.items()]

        doctor = {
            "required_llvm": lambda sdk: (sdk_version if sdk else "23.1.8", None),
            "llvm_requirements": lambda version: [(name,) for name in names],
            "diagnose": diagnose,
            "llvm_path_hint": lambda *args: {
                "directory": "/verified", "status": "verified",
                "ready_after_activation": True, "activation": "export PATH=/verified:$PATH",
            },
        }
        try:
            return API["preflight"](Path("/sdk"), initial, doctor, which)
        finally:
            self.assertEqual(initial, {"PATH": "/usr/bin", "KEEP": "unchanged"})

    def test_preflight_exact_path_and_neighbor(self):
        ok = {"clang-23": "ok", "llvm-nm-23": "ok", "ninja": "ok"}
        env, message = self.simulated_preflight(ok)
        self.assertEqual(env["PATH"], "/usr/bin")
        self.assertIn("dans le PATH", message)
        missing = {**ok, "clang-23": "missing", "llvm-nm-23": "missing"}
        env, message = self.simulated_preflight(missing, ok)
        self.assertEqual(env["PATH"], "/verified:/usr/bin")
        self.assertEqual(env["KEEP"], "unchanged")
        self.assertIn("voisin exact sélectionné", message)

    def test_preflight_rejects_bad_tool_and_version(self):
        ok = {"clang-23": "ok", "llvm-nm-23": "ok", "ninja": "ok"}
        for states in ({**ok, "clang-23": "wrong_version"},
                       {**ok, "llvm-nm-23": "unavailable"},
                       {**ok, "ninja": "missing"}):
            with self.assertRaisesRegex(ValueError, "Prérequis"):
                self.simulated_preflight(states, ok)
        # Le PATH de l'enfant est contrôlé à nouveau, même après un hint valide.
        with self.assertRaisesRegex(ValueError, "llvm-nm-23=missing"):
            self.simulated_preflight({**ok, "clang-23": "missing"},
                                     {**ok, "llvm-nm-23": "missing"})
        with self.assertRaisesRegex(ValueError, "différent du verrou"):
            self.simulated_preflight(ok, sdk_version="22.1.2")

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
