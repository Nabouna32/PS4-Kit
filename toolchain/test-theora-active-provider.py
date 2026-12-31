#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API = runpy.run_path(str(Path(__file__).with_name("theora-active-provider.py")))
resolve = API["resolve"]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def pack(root, name, files):
    for relative, content in files.items():
        path = root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
    manifest = root / "share" / (name + "-artifacts.sha256")
    manifest.write_text("".join(f"{sha(root/relative)}  ./{relative}\n"
                                for relative in sorted(files)))
    return sha(manifest)


class Theora(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "ps4-kit"
        self.sdk.mkdir()
        (self.root / "toolchain").mkdir()
        ogg = self.root / "ps4-kit-xiph/active/debug/ogg"
        oggsha = pack(ogg, "ogg", {"lib/libogg.a": b"!<arch>\n",
                                         "lib/pkgconfig/ogg.pc": b"pc",
                                         "share/ogg-profile": b"debug\n"})
        notice = b"license"
        lock = self.root / "toolchain/libtheora.lock.json"
        lock.write_text(json.dumps({"version": "1.2.0", "sdk_manifest_sha256": "a"*64,
                                   "license_sha256": hashlib.sha256(notice).hexdigest(),
                                   "ogg_manifest_sha256": {"debug": oggsha}}))
        self.prefix = self.root / "ps4-kit-libtheora/active/debug"
        files = {"include/theora/theora.h": b"header", "include/theora/theoraenc.h": b"header",
                 "include/theora/theoradec.h": b"header", "lib/libtheora.a": b"!<arch>\n",
                 "lib/libtheoraenc.a": b"!<arch>\n", "lib/libtheoradec.a": b"!<arch>\n",
                 "lib/pkgconfig/theora.pc": b"pc", "lib/pkgconfig/theoraenc.pc": b"pc",
                 "lib/pkgconfig/theoradec.pc": b"pc", "lib/cmake/Theora/TheoraConfig.cmake": b"cmake",
                 "share/libtheora.lock.json": lock.read_bytes(),
                 "share/libtheora-ogg.identity": (oggsha+"\n").encode(),
                 "share/sdk-manifest.sha256": ("a"*64+"\n").encode(),
                 "share/libtheora-profile": b"debug\n", "share/licenses/libtheora/COPYING": notice}
        manifest = pack(self.prefix, "libtheora", files)
        (self.root/"toolchain/libtheora-active.lock.json").write_text(json.dumps({
            "schema_version": 1, "version": "1.2.0", "source_lock_sha256": sha(lock),
            "profiles": {"debug": manifest}}))
        self.ogg = ogg
        def verify(sdk, expect_manifest_sha256):
            if sdk != self.sdk or expect_manifest_sha256 != "a"*64:
                raise ValueError("SDK différent")
        self.enterContext(patch.dict(resolve.__globals__, ROOT=self.root, SDK={"verify": verify}))

    def test_exact_and_wrong_path(self):
        self.assertEqual(resolve(self.sdk, "debug")["ogg"], str(self.ogg))
        with self.assertRaisesRegex(ValueError, "étranger"):
            resolve(self.sdk, "debug", self.root / "other")

    def test_tampering(self):
        (self.ogg / "lib/libogg.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk, "debug")
        (self.ogg / "lib/libogg.a").write_bytes(b"!<arch>\n")
        (self.prefix / "lib/libtheoraenc.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk, "debug")


if __name__ == "__main__":
    unittest.main()
