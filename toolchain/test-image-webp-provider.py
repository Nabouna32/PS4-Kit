#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("image-webp-provider.py")))
resolve=API["resolve"]


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class WebpProvider(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit"
        self.sdk.mkdir()
        self.provider=self.root/"ps4-kit-libwebp/active/debug"
        self.toolchain=self.root/"toolchain"
        self.toolchain.mkdir()
        self.lock=self.toolchain/"libwebp.lock.json"
        self.lock.write_text('{"version":"1.6.0"}')
        self.proof=self.toolchain/"webp-consumption.lock.json"
        self.proof.write_text(json.dumps({"schema_version":1,
            "historical_revision":"a"*40,"consumer_sdk_manifest_sha256":"b"*64}))
        self.history=self.toolchain/"avc-sdk-compatibility.json"
        self.key=f"ps4-kit-libwebp/{'a'*40}/debug/share/libwebp-artifacts.sha256"
        self.package()
        self.verified=[]
        mock=patch.dict(resolve.__globals__,{"ROOT":self.root,"SDK":{
            "verify":lambda sdk,**args:self.verified.append((sdk,args))}})
        mock.start()
        self.addCleanup(mock.stop)

    def package(self,profile="debug",source=None):
        data={"share/libwebp-profile":profile+"\n",
              "share/libwebp.lock.json":self.lock.read_text() if source is None else source,
              "lib/libwebp.a":"fixture"}
        for name,content in data.items():
            f=self.provider/name
            f.parent.mkdir(parents=True,exist_ok=True)
            f.write_text(content)
        manifest=self.provider/"share/libwebp-artifacts.sha256"
        manifest.write_text("".join(checksum(self.provider/name)+"  "+name+"\n"
                                     for name in sorted(data)))
        self.history.write_text(json.dumps({"additional_packages":{self.key:checksum(manifest)}}))

    def test_exact_active(self):
        result=resolve(self.sdk,"debug")
        self.assertEqual(result["prefix"],str(self.provider))
        self.assertIn(str(self.provider/"lib/libwebp.a"),result["inputs"])
        self.assertEqual(self.verified,[(self.sdk,{"expect_manifest_sha256":"b"*64})])

    def test_refuse_modified_inventory(self):
        (self.provider/"lib/libwebp.a").write_text("wrong")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")
        self.package()
        (self.provider/"unattested").touch()
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")

    def test_refuse_attested_wrong_profile_and_source(self):
        self.package("release")
        with self.assertRaisesRegex(ValueError,"Identité"):
            resolve(self.sdk,"debug")
        self.package(source='{"version":"other"}')
        with self.assertRaisesRegex(ValueError,"Identité"):
            resolve(self.sdk,"debug")

    def test_refuse_invalid_sdk_or_missing_profile(self):
        with self.assertRaises(KeyError):
            resolve(self.sdk,"release",self.provider)
        def fail(*args,**kwargs):
            raise ValueError("SDK différent")
        with patch.dict(resolve.__globals__,{"SDK":{"verify":fail}}):
            with self.assertRaisesRegex(ValueError,"SDK différent"):
                resolve(self.sdk,"debug")


if __name__=="__main__":
    unittest.main()
