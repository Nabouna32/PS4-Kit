#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation indépendante des trois codecs sans paquet libzip installé."""
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API = runpy.run_path(str(Path(__file__).with_name("libzip-codec-providers.py")))
SDK = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class CompressionInfo(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "ps4-kit"
        self.sdk.mkdir()
        (self.sdk / "header.h").write_text("source")
        manifest = self.sdk / "sdk-manifest.json"
        manifest.write_text(json.dumps({"schema_version": 2, "name": "PS4 Kit",
            "kit_commit": "a"*40, "headers_lock_sha256": "b"*64,
            "files": SDK["inventory"](self.sdk)}))
        self.reference = sha(manifest)
        self.toolchain = self.root / "toolchain"
        self.toolchain.mkdir()
        self.lock = {"version": "1.12.1", "sdk_manifest_sha256": self.reference,
                     "rich_codecs": {"providers": {mode: {} for mode in ("debug", "release")}}}
        self.enterContext(patch.dict(API["qualify_independent"].__globals__, ROOT=self.root))

    def make_codec(self, family, mode, marker=None):
        label, archive, module, version = API["CONTRACT"][family]
        root = self.root / ("ps4-kit-" + family) / "active" / mode
        for path, content in {"lib/" + archive: b"!<arch>\n",
                              "lib/pkgconfig/" + module: ("Version: " + version + "\n").encode(),
                              "share/" + label + "-profile": ((marker or mode) + "\n").encode()}.items():
            file = root / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(content)
        relative = "share/" + label + "-artifacts.sha256"
        manifest = root / relative
        manifest.write_text("".join(f"{sha(p)}  ./{p.relative_to(root)}\n" for p in sorted(root.rglob("*"))
                                    if p.is_file() and p != manifest))
        self.lock["rich_codecs"]["providers"][mode][family] = {
            "root": root.relative_to(self.root).as_posix(), "manifest": relative,
            "sha256": sha(manifest), "version": version}
        self.save()
        return root

    def save(self):
        source = self.toolchain / "libzip.lock.json"
        source.write_text(json.dumps(self.lock))
        (self.toolchain / "libzip-active.lock.json").write_text(json.dumps({
            "schema_version": 1, "version": self.lock["version"], "source_lock_sha256": sha(source)}))

    def test_independent_modes_without_other_codecs(self):
        for family in API["CONTRACT"]:
            for mode in ("debug", "release"):
                root = self.make_codec(family, mode)
                proof = API["qualify_independent"](self.sdk, mode, family)
                self.assertEqual(proof["prefix"], str(root))
                self.assertEqual(proof["manifest_sha256"],
                    self.lock["rich_codecs"]["providers"][mode][family]["sha256"])
        self.assertFalse((self.root / "ps4-kit-libzip").exists())

    def test_profile_and_tampering(self):
        root = self.make_codec("bzip2", "debug", marker="release")
        with self.assertRaisesRegex(ValueError, "Profil de compression"):
            API["qualify_independent"](self.sdk, "debug", "bzip2")
        root = self.make_codec("bzip2", "debug")
        (root / "lib/libbz2.a").write_bytes(b"foreign")
        with self.assertRaises(ValueError):
            API["qualify_independent"](self.sdk, "debug", "bzip2")

    def test_source_reference_and_path(self):
        self.make_codec("bzip2", "debug")
        source = self.toolchain / "libzip.lock.json"
        source.write_bytes(source.read_bytes() + b" ")
        with self.assertRaisesRegex(ValueError, "Attestation"):
            API["qualify_independent"](self.sdk, "debug", "bzip2")
        self.save()
        self.lock["sdk_manifest_sha256"] = "e"*64
        self.save()
        with self.assertRaises(ValueError):
            API["qualify_independent"](self.sdk, "debug", "bzip2")
        self.lock["sdk_manifest_sha256"] = self.reference
        self.lock["rich_codecs"]["providers"]["debug"]["bzip2"]["root"] = "ps4-kit-bzip2/active/release"
        self.save()
        with self.assertRaisesRegex(ValueError, "étranger"):
            API["qualify_independent"](self.sdk, "debug", "bzip2")


if __name__ == "__main__":
    unittest.main()
