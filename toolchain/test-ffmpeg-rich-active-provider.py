#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API = runpy.run_path(str(Path(__file__).with_name("ffmpeg-rich-active-provider.py")))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class FFmpegActiveTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "ps4-kit"
        self.sdk.mkdir()
        for name in ("lib/libz.a", "include/zlib.h"):
            p = self.sdk / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(name)
        self.prefix = self.root / "ps4-kit-ffmpeg-rich/active/debug"
        self.roots = {name: Path(root) for name, root in API["roots_for"](self.sdk, "debug").items()}
        ssl = self.roots["openssl"] / "share/openssl-zlib.identity"
        ssl.parent.mkdir(parents=True)
        ssl.write_text("identity")
        self.source = self.root / "source.json"
        self.proof = self.root / "proof.json"
        self.pins = {name: "a"*64 for name in API["DEPENDENCIES"]}
        self.pins["zlib"] = "b"*64
        self.source.write_text(json.dumps({"sdk_manifest_sha256": "b"*64,
                                            "providers": {"debug": self.pins}}))
        required = {
            "lib/cmake/FFmpeg/FFmpegConfig.cmake": b"config",
            "lib/cmake/FFmpeg/FFmpegConfigVersion.cmake": b"version",
            "share/ffmpeg-rich.lock.json": self.source.read_bytes(),
            "share/ffmpeg-profile": b"debug\n", "share/ffmpeg-license-profile": b"lgpl3\n",
            "share/ffmpeg-feature-profile": b"rich\n",
            "share/ffmpeg-dependencies.sha256": "".join(f"{self.pins[n]}  {n}-artifacts.sha256\n"
                for n in API["DEPENDENCIES"]).encode(),
            "share/ffmpeg-zlib.sha256": "".join(f"{sha(self.sdk / f)}  {Path(f).name}\n"
                for f in ("lib/libz.a", "include/zlib.h")).encode(),
            "share/ffmpeg-zlib.identity": ssl.read_bytes(),
            "share/ffmpeg-source.sha256": ("c"*64+"  ffmpeg-9.1.tar.xz\n").encode(),
            "share/ffmpeg-config-profile": b"#define CONFIG_GPL 0\n#define CONFIG_NONFREE 0\n#define CONFIG_VERSION3 1\n",
            "share/ffmpeg-config-components.h": b"components",
            "share/licenses/COPYING.LGPLv3": b"license",
        }
        for name in API["MODULES"]:
            required["lib/lib" + name + ".a"] = b"!<arch>\n"
            required["lib/pkgconfig/lib" + name + ".pc"] = b"pc"
        for name, data in required.items():
            dest = self.prefix / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        self.reseal()
        def verify(mode, sdk, roots, source, *, compatible, **kwargs):
            if (mode, sdk, source, compatible) != ("debug", self.sdk, self.source, True):
                raise ValueError("Mauvais contrat")
            self.assertEqual(roots, {name: str(p) for name,p in self.roots.items()})
            return self.roots, []
        self.enterContext(patch.dict(API["resolve"].__globals__, SOURCE=self.source, PROOF=self.proof,
                                     RICH={"resolve_roots": verify}))

    def reseal(self):
        manifest = self.prefix / "share/ffmpeg-artifacts.sha256"
        manifest.write_text("".join(f"{sha(p)}  ./{p.relative_to(self.prefix)}\n"
            for p in sorted(self.prefix.rglob("*")) if p.is_file() and p != manifest))
        self.proof.write_text(json.dumps({"schema_version": 1, "version": "9.1", "license_profile": "lgpl3",
            "sdk_manifest_sha256": "b"*64, "source_lock_sha256": sha(self.source), "source_archive_sha256": "c"*64,
            "profiles": {"debug": {"manifest_sha256": sha(manifest),
                                   "components_sha256": sha(self.prefix / "share/ffmpeg-config-components.h"),
                                   "profile_sha256": sha(self.prefix / "share/ffmpeg-config-profile")}}}))

    def test_exact_arguments_and_paths(self):
        data = API["resolve"](self.sdk, "debug")
        self.assertEqual(data["prefix"], str(self.prefix))
        self.assertEqual(len(data["cmake_args"]), 23)
        self.assertIn("-DFFMPEG_LICENSE_PROFILE=lgpl3", data["cmake_args"])
        self.assertIn("-DFFMPEG_AOM_ROOT=" + str(self.roots["aom"]), data["cmake_args"])
        self.assertEqual(self.roots["harfbuzz"], self.root / "ps4-kit-freetype-rich/active/debug/harfbuzz")
        with self.assertRaisesRegex(ValueError, "étranger"):
            API["resolve"](self.sdk, "debug", self.root)

    def test_resealed_wrong_licence_and_closure(self):
        path = self.prefix / "share/ffmpeg-license-profile"
        path.write_text("gpl3\n")
        self.reseal()
        with self.assertRaisesRegex(ValueError, "incomplet"):
            API["resolve"](self.sdk, "debug")
        path.write_text("lgpl3\n")
        (self.prefix / "share/ffmpeg-dependencies.sha256").write_text("different")
        self.reseal()
        with self.assertRaisesRegex(ValueError, "Fermeture de dépendances"):
            API["resolve"](self.sdk, "debug")

    def test_tampering_and_source_identity(self):
        (self.prefix / "lib/libavcodec.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            API["resolve"](self.sdk, "debug")
        self.source.write_text(self.source.read_text() + " ")
        with self.assertRaisesRegex(ValueError, "Contrat FFmpeg"):
            API["resolve"](self.sdk, "debug")

    def test_resealed_wrong_zlib(self):
        (self.prefix / "share/ffmpeg-zlib.sha256").write_text("different")
        self.reseal()
        with self.assertRaisesRegex(ValueError, "zlib FFmpeg"):
            API["resolve"](self.sdk, "debug")


if __name__ == "__main__":
    unittest.main()
