#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API = runpy.run_path(str(Path(__file__).with_name("libzip-active-provider.py")))
resolve = API["resolve"]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Libzip(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "ps4-kit"
        self.toolchain = self.root / "toolchain"
        self.toolchain.mkdir()
        patchfile = self.toolchain / "libzip-1.12.1-entropy.patch"
        patchfile.write_bytes(b"patch")
        expected = {}
        for name in ("lib/libz.a", "include/zlib.h", "include/zconf.h"):
            file = self.sdk / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(name)
            expected[name] = sha(file)
        notice = b"license"
        budget = self.toolchain / "libzip-1.12.1-codec-budget.patch"
        budget.write_bytes(b"budget")
        codecs = {}
        for family, manifest, archive, pc, version in (
            ("bzip2", "bzip2", "libbz2.a", "bzip2.pc", "1.0.8"),
            ("liblzma", "xz", "liblzma.a", "liblzma.pc", "5.8.5"),
            ("zstd", "zstd", "libzstd.a", "libzstd.pc", "1.6.0"),
        ):
            root = self.root / ("ps4-kit-" + family) / "active/debug"
            data = {"lib/" + archive: b"!<arch>\n", "lib/pkgconfig/" + pc: ("Version: " + version + "\n").encode()}
            for name, value in data.items():
                dest = root / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(value)
            spec = "share/" + manifest + "-artifacts.sha256"
            m = root / spec
            m.parent.mkdir(parents=True, exist_ok=True)
            m.write_text("".join(f"{sha(root/name)}  ./{name}\n" for name in sorted(data)))
            codecs[family] = {"root": root.relative_to(self.root).as_posix(), "manifest": spec,
                              "sha256": sha(m), "version": version}
        lock = self.toolchain / "libzip.lock.json"
        lock.write_text(json.dumps({"version": "1.12.1", "sdk_manifest_sha256": "a"*64,
                                   "patch_sha256": sha(patchfile),
                                   "license_sha256": hashlib.sha256(notice).hexdigest(),
                                   "siphash_notice_sha256": hashlib.sha256(notice).hexdigest(),
                                   "zlib_files": {"target": expected},
                                   "rich_codecs": {"patch_sha256": sha(budget), "providers": {"debug": codecs}}}))
        self.prefix = self.root / "ps4-kit-libzip/active/debug"
        files = {"include/zip.h": b"header", "include/zipconf.h": b"config",
                 "lib/libzip.a": b"!<arch>\n", "lib/pkgconfig/libzip.pc": b"pc",
                 "lib/cmake/libzip/libzip-config.cmake": b"config",
                 "lib/cmake/libzip/libzip-config-version.cmake": b"version",
                 "share/libzip.lock.json": lock.read_bytes(),
                 "share/libzip-zlib.sha256": "".join(f"{h}  {n}\n" for n,h in sorted(expected.items())).encode(),
                 "share/sdk-manifest.sha256": ("a"*64+"\n").encode(),
                 "share/libzip-profile": b"debug\n", "share/licenses/libzip/LICENSE": notice,
                 "share/licenses/libzip/SipHash-CC0.txt": notice}
        for name, content in files.items():
            dest = self.prefix / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(content)
        manifest = self.prefix / "share/libzip-artifacts.sha256"
        manifest.write_text("".join(f"{sha(self.prefix/name)}  ./{name}\n" for name in sorted(files)))
        (self.toolchain / "libzip-active.lock.json").write_text(json.dumps({
            "schema_version": 1, "version": "1.12.1", "source_lock_sha256": sha(lock),
            "profiles": {"debug": sha(manifest)}}))
        def verify(sdk, expect_manifest_sha256):
            if sdk != self.sdk or expect_manifest_sha256 != "a"*64:
                raise ValueError("SDK différent")
        self.enterContext(patch.dict(resolve.__globals__, ROOT=self.root, SDK={"verify": verify}))

    def test_exact_and_wrong_path(self):
        value = resolve(self.sdk, "debug")
        self.assertEqual(value["zlib"], str(self.sdk))
        self.assertEqual(value["prefix"], str(self.prefix))
        with self.assertRaisesRegex(ValueError, "étranger"):
            resolve(self.sdk, "debug", self.root / "other")

    def test_zlib_header_modified(self):
        (self.sdk / "include/zlib.h").write_text("different")
        with self.assertRaisesRegex(ValueError, "Fournisseur zlib différent"):
            resolve(self.sdk, "debug")

    def test_codec_header_modified(self):
        (self.root / "ps4-kit-zstd/active/debug/lib/libzstd.a").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "Artefact modifié"):
            resolve(self.sdk, "debug")

    def test_budget_patch_modified(self):
        (self.toolchain / "libzip-1.12.1-codec-budget.patch").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "Source libzip différente"):
            resolve(self.sdk, "debug")

    def test_provider_modified(self):
        (self.prefix / "lib/libzip.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk, "debug")


if __name__ == "__main__":
    unittest.main()
