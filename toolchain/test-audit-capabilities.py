#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier le choix du compilateur hors SDK réel et la séparation JSON/diagnostic."""
import contextlib
import hashlib
import io
from pathlib import Path
import runpy
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
API = runpy.run_path(str(HERE / "audit-capabilities.py"))
LOCK = hashlib.sha256((HERE / "orbis-runtime.lock").read_bytes()).hexdigest()


class AuditEnvironment(unittest.TestCase):
    def test_header_inventory_preserves_default_and_can_include_nested_types(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for name in ("orbis/AudioOut.h", "orbis/_types/audio_out.h",
                         "orbis/_types/readme.txt", "ps4-kit/audio_port.h",
                         "ps4-kit/detail/extra.h"):
                path = root / "include" / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            self.assertEqual(list(API["header_inventory"](root)),
                             ["orbis/AudioOut.h", "ps4-kit/audio_port.h"])
            self.assertEqual(list(API["header_inventory"](root, True)),
                             ["orbis/AudioOut.h", "orbis/_types/audio_out.h",
                              "ps4-kit/audio_port.h", "ps4-kit/detail/extra.h"])

    def test_recursive_probe_repeats_real_include_and_selects_mode(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            bin_dir = root / "bin"
            bin_dir.mkdir()
            driver = bin_dir / "ps4-kit-cc"
            driver.write_text("#!/bin/sh\ntest \"$PS4_KIT_MODE\" = release && test \"$1\" = -std=c17\n")
            driver.chmod(0o700)
            result = API["probe"](root, root, "c", "orbis/_types/net.h", "release",
                                  environment={}, double_include=True)
            self.assertEqual(result, "OK")
            self.assertEqual((root / "test.c").read_text(),
                             "#include <orbis/_types/net.h>\n#include <orbis/_types/net.h>\n")

    def test_selects_current_sdk_and_keeps_stdout_json_clean(self):
        environment = {"PATH": "/original", "OTHER": "unchanged"}
        home = Path("/test/home")
        calls = []

        def resolver(env, directory):
            calls.append((env, directory))
            print("LLVM exact")
            return dict(env, PATH="/llvm/bin:" + env["PATH"])

        out, diagnostics = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(diagnostics):
            selected = API["compiler_environment"](
                {"runtime_lock_sha256": LOCK}, environment, home, resolver=resolver)
        self.assertEqual(calls, [(environment, home)])
        self.assertEqual(selected, {"PATH": "/llvm/bin:/original", "OTHER": "unchanged"})
        self.assertEqual(environment["PATH"], "/original")
        self.assertEqual(out.getvalue(), "")
        self.assertIn("LLVM exact", diagnostics.getvalue())

    def test_historical_preserves_explicit_environment(self):
        environment = {"PATH": "/historic"}
        def forbidden(*args):
            self.fail("Never select current LLVM for a different runtime")
        for manifest in ({}, {"runtime_lock_sha256": "0"*64}):
            diagnostics = io.StringIO()
            with contextlib.redirect_stderr(diagnostics):
                result = API["compiler_environment"](
                    manifest, environment, Path("/test"), resolver=forbidden)
            self.assertEqual(result, environment)
            self.assertIsNot(result, environment)
            self.assertIn("historique", diagnostics.getvalue())

    def test_unavailable_current_compiler_remains_an_error(self):
        def missing(*args):
            raise ValueError("LLVM absent")
        out = io.StringIO()
        with contextlib.redirect_stdout(out), self.assertRaisesRegex(ValueError, "LLVM absent"):
            API["compiler_environment"](
                {"runtime_lock_sha256": LOCK}, {}, Path("/test"), resolver=missing)
        self.assertEqual(out.getvalue(), "")


if __name__ == "__main__":
    unittest.main()
