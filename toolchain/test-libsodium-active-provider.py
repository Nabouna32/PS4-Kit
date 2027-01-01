#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API = runpy.run_path(str(Path(__file__).with_name("libsodium-active-provider.py")))
resolve = API["resolve"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Sodium(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "ps4-kit"
        self.sdk.mkdir()
        (self.root / "toolchain").mkdir()
        self.source = self.root / "toolchain/libsodium.lock.json"
        identity = "a" * 64
        sha = lambda data: hashlib.sha256(data).hexdigest()
        self.source.write_text(json.dumps({"version": "1.0.23", "sdk_manifest_sha256": identity,
                                           "patch_sha256": sha(b"patch"), "license_sha256": sha(b"licence"),
                                           "authors_sha256": sha(b"authors")}))
        self.proof = self.root / "toolchain/libsodium-active.lock.json"
        self.prefix = self.root / "ps4-kit-libsodium/active/debug"
        self.files = {
            "include/sodium.h": b"header",
            "include/sodium/version.h": b"#define SODIUM_LIBRARY_MINIMAL 1\n#define SODIUM_LIBRARY_PS4_KIT_ORBIS 1\n",
            "lib/libsodium.a": b"!<arch>\n", "lib/pkgconfig/libsodium.pc": b"pc",
            "lib/cmake/Sodium/SodiumConfig.cmake": b"cmake",
            "share/libsodium-profile": b"debug\n",
            "share/libsodium-capability": b"system-entropy-no-protected-allocation\n",
            "share/sdk-manifest.sha256": (identity + "\n").encode(),
            "share/libsodium.lock.json": self.source.read_bytes(),
            "share/libsodium-1.0.23-orbis-profile.patch": b"patch",
            "share/licenses/libsodium/LICENSE": b"licence",
            "share/licenses/libsodium/AUTHORS": b"authors",
            "share/licenses/libsodium/NOTICES.txt": b"notices",
            "share/licenses/libsodium/CC0-1.0.txt": b"cc0",
        }
        self.pack()

        def verify(sdk, expect_manifest_sha256):
            if sdk != self.sdk or expect_manifest_sha256 != identity:
                raise ValueError("SDK différent")

        self.enterContext(patch.dict(resolve.__globals__, {"ROOT": self.root, "SDK": {"verify": verify}}))

    def pack(self):
        for name, value in self.files.items():
            f = self.prefix / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(value)
        manifest = self.prefix / "share/libsodium-artifacts.sha256"
        manifest.write_text("".join(f"{digest(self.prefix / n)}  ./{n}\n" for n in sorted(self.files)))
        self.proof.write_text(json.dumps({"schema_version": 1, "version": "1.0.23",
            "source_lock_sha256": digest(self.source), "consumer_sdk_manifest_sha256": "a" * 64,
            "capability": "system-entropy-no-protected-allocation", "profiles": {"debug": digest(manifest)},
            "notices_sha256": digest(self.prefix / "share/licenses/libsodium/NOTICES.txt"),
            "cc0_sha256": digest(self.prefix / "share/licenses/libsodium/CC0-1.0.txt")}))

    def test_new_attested_build_origin(self):
        self.files["share/sdk-manifest.sha256"]=("b"*64+"\n").encode()
        self.pack()
        with self.assertRaisesRegex(ValueError,"Origine SDK cible différente"):
            resolve(self.sdk,"debug")
        proof=json.loads(self.proof.read_text())
        proof["consumer_sdk_manifest_sha256"]="b"*64
        self.proof.write_text(json.dumps(proof))
        def verify(sdk,expect_manifest_sha256):
            if sdk!=self.sdk or expect_manifest_sha256!="b"*64:
                raise ValueError("SDK différent")
        with patch.dict(resolve.__globals__, SDK={"verify":verify}):
            self.assertEqual(resolve(self.sdk,"debug")["prefix"],str(self.prefix))

    def test_exact(self):
        self.assertEqual(resolve(self.sdk, "debug")["capability"], "system-entropy-no-protected-allocation")

    def test_profile_and_header_must_match(self):
        self.files["share/libsodium-capability"] = b"native-host\n"
        self.pack()
        with self.assertRaisesRegex(ValueError, "Profil Sodium"):
            resolve(self.sdk, "debug")
        self.files["share/libsodium-capability"] = b"system-entropy-no-protected-allocation\n"
        self.files["include/sodium/version.h"] = b"#define SODIUM_LIBRARY_MINIMAL 1\n"
        self.pack()
        with self.assertRaisesRegex(ValueError, "Profil Sodium"):
            resolve(self.sdk, "debug")

    def test_archive_modified(self):
        (self.prefix / "lib/libsodium.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk, "debug")


if __name__ == "__main__":
    unittest.main()
