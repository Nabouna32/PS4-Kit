#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import json
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest

API=runpy.run_path(str(Path(__file__).with_name("medialibrary_bank.py")))
BUILD=runpy.run_path(str(Path(__file__).with_name("build-medialibrary.py")))


class BankTest(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root=Path(self.temp.name).resolve()
        self.vlc=root/"fixture"
        self.vlc.mkdir()
        self.build=self.vlc/"build"
        self.build.mkdir()
        self.sdk=root/"sdk"
        self.sdk.mkdir()
        (self.sdk/"sdk-manifest.json").write_text("{}")
        self.git("init","-q")
        (self.vlc/"include").mkdir()
        (self.vlc/"include/api.h").write_text("int fixture(void);")
        self.git("add","include")
        self.git("-c","user.name=Fixture","-c","user.email=fixture@example.invalid",
                 "commit","-qm","fixture")
        self.source=self.git("rev-parse","HEAD").strip()
        for name in API["CORE"]+API["INPUTS"]+("modules/plugin.a",):
            path=self.build/name
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text(name)
        (self.build/"archives.txt").write_text("modules/plugin.a\n")
        manifest=root/"fixture-provider/active/share/fixture-artifacts.sha256"
        manifest.parent.mkdir(parents=True)
        manifest.write_text("fixture")
        (self.build/"inputs.json").write_text(json.dumps({"zlib":API["digest"](self.sdk/"sdk-manifest.json"),"fixture":API["digest"](manifest)}))
        (self.build/"providers.json").write_text(json.dumps({"fixture":"fixture-provider/active"}))
        self.manifest=manifest

    def git(self,*args):
        return subprocess.check_output(["git","-C",str(self.vlc),*args],text=True)

    def test_record_without_elf_and_detect_archive_delta(self):
        self.assertIsNone(API["verify"](self.build))
        proof=API["record"](self.build,self.sdk)
        self.assertEqual(API["verify"](self.build),proof)
        self.assertFalse((self.build/"vlc.elf").exists())
        self.assertEqual(BUILD["verify_vlc_headers"](self.build),proof["headers_sha256"])
        # Un ancien lien ne doit pas masquer une banque falsifiée.
        (self.build/"link-proof.json").write_text(json.dumps({"source":self.source}))
        (self.build/"modules/plugin.a").write_text("different")
        with self.assertRaises(ValueError):
            BUILD["verify_vlc_headers"](self.build)

    def test_legacy_and_header_modification(self):
        (self.build/"link-proof.json").write_text(json.dumps({"source":self.source}))
        self.assertEqual(BUILD["verify_vlc_headers"](self.build),API["header_tree"](self.vlc,self.source))
        API["record"](self.build,self.sdk)
        (self.vlc/"include/api.h").write_text("int changed(void);")
        with self.assertRaises(subprocess.CalledProcessError):
            API["verify"](self.build)

    def test_wrong_sdk_or_escaped_plugin(self):
        (self.sdk/"sdk-manifest.json").write_text("different")
        with self.assertRaises(ValueError):
            API["record"](self.build,self.sdk)
        (self.sdk/"sdk-manifest.json").write_text("{}")
        (self.build/"archives.txt").write_text("../outside.a\n")
        with self.assertRaises(ValueError):
            API["record"](self.build,self.sdk)
        self.assertIsNone(API["verify"](self.build))

    def test_provider_manifest_changed(self):
        API["record"](self.build,self.sdk)
        API["provider_receipts"](self.build,self.sdk)
        self.manifest.write_text("different")
        with self.assertRaises(ValueError):
            API["provider_receipts"](self.build,self.sdk)
        with self.assertRaises(ValueError):
            API["record"](self.build,self.sdk)

    def test_broken_symlink_not_legacy(self):
        (self.build/"link-proof.json").write_text(json.dumps({"source":self.source}))
        (self.build/API["BANK"]).symlink_to(self.build/"not-present")
        with self.assertRaises(ValueError):
            BUILD["verify_vlc_headers"](self.build)


if __name__=="__main__":
    unittest.main()
