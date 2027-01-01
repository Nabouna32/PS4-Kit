#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier le choix du compilateur hors SDK réel et la séparation JSON/diagnostic."""
import contextlib
import hashlib
import io
from pathlib import Path
import runpy
import unittest

HERE = Path(__file__).resolve().parent
API = runpy.run_path(str(HERE / "audit-capabilities.py"))
LOCK = hashlib.sha256((HERE / "orbis-runtime.lock").read_bytes()).hexdigest()


class AuditEnvironment(unittest.TestCase):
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
