#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

resolve = runpy.run_path(str(Path(__file__).with_name("lz4-active-provider.py")))["resolve"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class LZ4(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root/"ps4-kit"
        self.sdk.mkdir()
        (self.root/"toolchain").mkdir()
        self.lock = self.root/"toolchain/lz4.lock.json"
        self.lock.write_text('{"version":"1.12.0"}')
        self.proof = self.root/"toolchain/lz4-active-providers.json"
        self.prefix = self.root/"ps4-kit-lz4/active/debug"
        self.files = {"include/lz4.h": b"header", "include/lz4hc.h": b"header",
                      "include/lz4frame.h": b"header", "lib/liblz4.a": b"!<arch>\n",
                      "lib/cmake/lz4/lz4Config.cmake": b"cmake",
                      "lib/pkgconfig/liblz4.pc": b"pc",
                      "share/lz4-profile": b"debug\n", "share/lz4.lock.json": self.lock.read_bytes()}
        self.make_package()
        def verify(sdk, expect_manifest_sha256):
            if sdk != self.sdk or expect_manifest_sha256 != "a"*64:
                raise ValueError("SDK différent")
        self.enterContext(patch.dict(resolve.__globals__, {"ROOT": self.root, "SDK": {"verify":verify}}))

    def make_package(self):
        for name, value in self.files.items():
            p = self.prefix/name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(value)
        manifest = self.prefix/"share/lz4-artifacts.sha256"
        manifest.write_text("".join(f"{digest(self.prefix/name)}  ./{name}\n"
                                     for name in sorted(self.files)))
        self.proof.write_text(json.dumps({"schema_version":1,"version":"1.12.0",
            "source_lock_sha256":digest(self.lock),"sdk_manifest_sha256":"a"*64,
            "profiles":{"debug":digest(manifest)}}))

    def test_exact_package(self):
        self.assertEqual(resolve(self.sdk,"debug"), {"version":"1.12.0","prefix":str(self.prefix)})
        with self.assertRaises(ValueError):
            resolve(self.sdk,"host")

    def test_wrong_profile_and_archive(self):
        self.files["share/lz4-profile"] = b"release\n"
        self.make_package()
        with self.assertRaisesRegex(ValueError,"profil"):
            resolve(self.sdk,"debug")
        self.files["share/lz4-profile"] = b"debug\n"
        self.files["lib/liblz4.a"] = b"not an archive"
        self.make_package()
        with self.assertRaisesRegex(ValueError,"Archive"):
            resolve(self.sdk,"debug")

    def test_tampered_package_and_wrong_sdk(self):
        (self.prefix/"lib/liblz4.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")
        self.make_package()
        record=json.loads(self.proof.read_text())
        record["sdk_manifest_sha256"]="b"*64
        self.proof.write_text(json.dumps(record))
        with self.assertRaisesRegex(ValueError,"SDK"):
            resolve(self.sdk,"debug")


if __name__ == "__main__":
    unittest.main()
