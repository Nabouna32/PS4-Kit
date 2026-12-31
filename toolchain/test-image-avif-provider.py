#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("image-avif-provider.py")))
resolve=API["resolve"]
G=resolve.__globals__


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class ImageAvifProvider(unittest.TestCase):
    def setUp(self):
        area=tempfile.TemporaryDirectory()
        self.addCleanup(area.cleanup)
        self.root=Path(area.name).resolve()
        self.sdk=self.root/"ps4-kit"
        self.sdk.mkdir()
        self.avif=self.root/"ps4-kit-libavif-decode/active/debug"
        self.dav=self.root/"ps4-kit-dav1d/active/debug"
        self.lock=self.root/"source.json"
        self.proof=self.root/"consumer.json"
        self.dav_sha=self.package(self.dav,"dav1d",{"share/dav1d-profile":"debug\n"})
        self.lock.write_text(json.dumps({"sdk_manifest_sha256":"source",
            "providers":{"debug":{"dav1d":self.dav_sha}}}))
        self.feature="decode"
        self.package_avif()
        self.verified=[]
        context=patch.dict(G,{"LOCK":self.lock,"CONSUMPTION":self.proof,
            "VERIFY":{"verify":lambda sdk,**args:self.verified.append((sdk,args))}})
        context.start()
        self.addCleanup(context.stop)

    def package(self,root,name,data):
        for relative,content in data.items():
            path=root/relative
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text(content)
        manifest=root/"share"/(name+"-artifacts.sha256")
        manifest.write_text("".join(checksum(root/relative)+"  "+relative+"\n"
                                     for relative in sorted(data)))
        return checksum(manifest)

    def package_avif(self,profile="debug"):
        sha=self.package(self.avif,"libavif",{
            "share/libavif-profile":profile+"\n",
            "share/libavif-feature-profile":self.feature+"\n",
            "share/libavif.lock.json":self.lock.read_text(),
            "share/libavif-dependencies.sha256":self.dav_sha+"  dav1d\n",
            "lib/libavif.a":"fixture"})
        self.proof.write_text(json.dumps({"schema_version":1,
            "source_sdk_manifest_sha256":"source",
            "consumer_sdk_manifest_sha256":"consumer",
            "profiles":{"debug":sha}}))

    def test_exact_profile_and_sdk(self):
        result=resolve(self.sdk,"debug")
        self.assertEqual(result["avif"],str(self.avif))
        self.assertEqual(result["dav1d"],str(self.dav))
        self.assertEqual(self.verified,[(self.sdk,{"expect_manifest_sha256":"consumer"})])
        self.assertIn(str(self.avif/"lib/libavif.a"),result["inputs"])

    def test_refuse_full_even_with_valid_inventory(self):
        self.feature="full"
        self.package_avif()
        with self.assertRaisesRegex(ValueError,"Fermeture"):
            resolve(self.sdk,"debug")

    def test_refuse_wrong_profile(self):
        self.package_avif("release")
        with self.assertRaisesRegex(ValueError,"Profil"):
            resolve(self.sdk,"debug")

    def test_refuse_modified_dav1d_or_extra_file(self):
        p=self.dav/"share/dav1d-profile"
        p.write_text("release\n")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")
        p.write_text("debug\n")
        (self.avif/"extra").touch()
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")

    def test_refuse_sdk_verification_failure(self):
        with patch.dict(G,{"VERIFY":{"verify":lambda *args,**kw: self.fail_sdk()}}):
            with self.assertRaisesRegex(ValueError,"SDK"):
                resolve(self.sdk,"debug")

    @staticmethod
    def fail_sdk():
        raise ValueError("SDK différent")


if __name__=="__main__":
    unittest.main()
