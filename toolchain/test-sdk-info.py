#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("sdk-info.py")))


class InfoTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.config = self.root / API["CONFIG"]
        for name, value in {
            API["CONFIG"]: "add_library(PS4Kit::Example INTERFACE IMPORTED)\n",
            "include/ps4-kit/example.h": "/* test */",
            "include/ps4-kit/private/example.h": "/* internal */",
            "lib/libexample.a": "archive",
            "lib/debug/libextra.a": "debug",
            "lib/libSceExample.so": "module",
        }.items():
            f = self.root / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text(value)
        self.manifest = self.root / "sdk-manifest.json"
        value = {"schema_version": 2, "name": "PS4 Kit", "kit_commit": "a"*40,
                 "headers_lock_sha256": "b"*64,
                 "files": API["VERIFY"]["inventory"](self.root)}
        self.manifest.write_text(json.dumps(value))
        self.digest = hashlib.sha256(self.manifest.read_bytes()).hexdigest()

    def test_inventory(self):
        info = API["inspect"](self.root, expected_manifest=self.digest,
                              expected_commit="a"*40)
        self.assertEqual(info["file_count"], 6)
        self.assertEqual(info["cmake_targets_declared"], ["PS4Kit::Example"])
        self.assertEqual(info["public_headers"], ["include/ps4-kit/example.h"])
        self.assertEqual(info["private_headers"], ["include/ps4-kit/private/example.h"])
        self.assertEqual(info["link_modules"], ["lib/libSceExample.so"])
        self.assertEqual(info["static_archives"], ["lib/debug/libextra.a", "lib/libexample.a"])
        self.assertEqual(info["target_execution"], "NOT_PERFORMED")

    def test_manifest_and_commit_mismatch(self):
        for keyword in ({"expected_manifest": "0"*64}, {"expected_commit": "0"*40}):
            with self.assertRaises(ValueError):
                API["inspect"](self.root, **keyword)

    def test_invalid_export(self):
        self.config.write_text("invalid")
        with self.assertRaises(ValueError):
            API["inspect"](self.root)

    def test_extra_file(self):
        (self.root / "unexpected").write_text("extra")
        with self.assertRaises(ValueError):
            API["inspect"](self.root)

    def test_symlink(self):
        (self.root / "redirect").symlink_to(self.config)
        with self.assertRaises(ValueError):
            API["inspect"](self.root)

    def test_optional_provider(self):
        # Le répertoire extérieur du test isole le SDK et les fournisseurs frères.
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            sdk.mkdir()
            active = base / "ps4-kit-example/active/debug"
            (active / "share").mkdir(parents=True)
            (active / "lib").mkdir()
            (active / "lib/libexample.a").write_text("archive")
            (active / "share/example.lock.json").write_text('{"version":"1.0"}')
            (active / "share/sdk-manifest.sha256").write_text("1"*64+"\n")
            manifest = active / "share/example-artifacts.sha256"
            manifest.write_text("".join(
                f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(active)}\n"
                for p in sorted(active.rglob("*")) if p.is_file()))
            info = API["inspect_provider"](sdk, "example", "1"*64)
            self.assertEqual(info["packages"][0]["sdk_identity"], "matches")
            self.assertEqual(info["packages"][0]["version"], "1.0")
            self.assertEqual(API["inspect_provider"](sdk, "example", "2"*64)["packages"][0]["sdk_identity"], "differs")
            (active / "lib/libexample.a").write_text("altered")
            with self.assertRaises(ValueError):
                API["inspect_provider"](sdk, "example", "1"*64)
            for family in ("other", "../example"):
                with self.assertRaises(ValueError):
                    API["inspect_provider"](sdk, family, "1"*64)

    def test_noncanonical(self):
        with self.assertRaises(ValueError):
            API["inspect"](self.root / "lib" / "..")


if __name__ == "__main__":
    unittest.main()
