#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests de la fermeture riche, sans compiler ni télécharger FFmpeg."""
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("resolve-ffmpeg-rich.py")))
SDK = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class RichProviderTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "sdk"
        self.sdk.mkdir()
        (self.sdk / "header.h").write_text("sdk")
        manifest = self.sdk / "sdk-manifest.json"
        manifest.write_text(json.dumps({"schema_version": 2, "name": "PS4 Kit",
            "kit_commit": "a"*40, "headers_lock_sha256": "b"*64,
            "files": SDK["inventory"](self.sdk)}))
        self.commit = sha(manifest)
        self.provider = self.root / "bzip2/debug"
        self.artifact = self.provider / "lib/libbz2.a"
        self.artifact.parent.mkdir(parents=True)
        self.artifact.write_bytes(b"!<arch>\n")
        self.manifest = self.provider / "share/bzip2-artifacts.sha256"
        self.manifest.parent.mkdir()
        self.manifest.write_text(f"{sha(self.artifact)}  ./lib/libbz2.a\n")
        self.lock_path = self.root / "lock.json"
        self.lock = {"schema_version": 1, "profile": "rich", "sdk_manifest_sha256": self.commit,
                     "providers": {"debug": {"zlib": self.commit, "bzip2": sha(self.manifest)}}}
        self.lock_path.write_text(json.dumps(self.lock))
        self.spec = self.root / "spec.json"
        self.roots = {"zlib": str(self.sdk), "bzip2": str(self.provider)}
        self.save()

    def save(self):
        self.spec.write_text(json.dumps(self.roots))

    def resolve(self, mode="debug"):
        return API["resolve"](mode, self.sdk, self.spec, self.lock_path)

    def test_exact(self):
        self.assertEqual(self.resolve(), {"zlib": self.sdk, "bzip2": self.provider})
        with self.assertRaisesRegex(ValueError, "Profil SDK"):
            self.resolve("host")

    def test_changed_or_extra_provider_file(self):
        self.artifact.write_bytes(b"foreign")
        with self.assertRaises(ValueError):
            self.resolve()
        self.artifact.write_bytes(b"!<arch>\n")
        (self.provider / "extra").write_text("foreign")
        with self.assertRaises(ValueError):
            self.resolve()

    def test_redirected_or_missing_provider(self):
        self.roots["bzip2"] = str(self.root / "alias")
        (self.root / "alias").symlink_to(self.provider, target_is_directory=True)
        self.save()
        with self.assertRaisesRegex(ValueError, "Chemin"):
            self.resolve()
        self.roots.pop("bzip2")
        self.save()
        with self.assertRaisesRegex(ValueError, "Ensemble"):
            self.resolve()

    def test_zlib_must_be_sdk(self):
        self.roots["zlib"] = str(self.provider)
        self.save()
        with self.assertRaisesRegex(ValueError, "zlib cible"):
            self.resolve()

    def test_sdk_inventory_and_manifest(self):
        (self.sdk / "header.h").write_text("changed")
        with self.assertRaises(ValueError):
            self.resolve()


if __name__ == "__main__":
    unittest.main()
