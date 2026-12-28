#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contrôler le contrat de paquet sans télécharger d'archive en CI."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("install_port", Path(__file__).with_name("install-port.py"))
PORT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PORT)


class PackageMetadata(unittest.TestCase):
    def test_manifest_and_cache(self):
        lock = json.loads(PORT.GLM_LOCK.read_text())
        self.assertEqual(lock["version"], "1.0.3")
        # Données arbitraires de test, pas de faux GLM ni de compilation.
        fixture = {Path("include/example.hpp"): b"fixture", Path("licenses/glm/copying.txt"): b"notice"}
        files = PORT.glm_metadata(fixture, lock)
        manifest = Path("share/glm-artifacts.sha256")
        expected = files.pop(manifest)
        self.assertEqual(expected.decode().splitlines(), [
            f"{hashlib.sha256(data).hexdigest()}  ./{path.as_posix()}"
            for path, data in sorted(files.items(), key=lambda item: item[0].as_posix())
        ])
        self.assertEqual(json.loads(files[Path("share/glm.lock.json")]), lock)
        self.assertEqual(files[Path("share/glm-profile")], b"header-only\n")
        self.assertIn(b"Version: 1.0.3", files[Path("lib/pkgconfig/glm.pc")])
        self.assertIn(b"Libs:\n", files[Path("lib/pkgconfig/glm.pc")])
        files[manifest] = expected
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            first, second = root / "one", root / "two"
            self.assertEqual(PORT.install(files, first), "Installation terminée")
            self.assertEqual(PORT.install(files, first), "Cache vérifié")
            self.assertEqual(PORT.install(files, second), "Installation terminée")
            self.assertEqual((first / manifest).read_bytes(), (second / manifest).read_bytes())
            (first / "extra").write_text("extra")
            with self.assertRaisesRegex(ValueError, "altérée"):
                PORT.install(files, first)
            self.assertEqual((first / "extra").read_text(), "extra")
            (root / "sdk").mkdir()
            (root / "sdk/sdk-manifest.json").touch()
            with self.assertRaisesRegex(ValueError, "distinct du SDK"):
                PORT.install(files, root / "sdk/glm")
            invalid = root / "not.zip"
            invalid.write_text("invalid")
            with self.assertRaisesRegex(ValueError, "Empreinte incorrecte"):
                PORT.glm(invalid)


if __name__ == "__main__":
    unittest.main()
