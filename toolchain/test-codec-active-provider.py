#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("codec-active-provider.py")))
resolve=API["resolve"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Codecs(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit"
        self.sdk.mkdir()
        (self.root/"toolchain").mkdir()
        self.proof=self.root/"toolchain/codec-active-providers.json"
        self.record={"schema_version":1,"consumer_sdk_manifest_sha256":"a"*64,"families":{}}
        self.family="libaom"
        self.lock=self.root/"toolchain/libaom.lock.json"
        self.lock.write_text('{"version":"3.15.3","sdk_manifest_sha256":"historical"}')
        self.active=self.root/"ps4-kit-libaom/active/debug"
        self.history=self.root/"ps4-kit-libaom"/("e"*40)/"debug"
        self.files={"include/aom/aom_codec.h":b"header","lib/libaom.a":b"!<arch>\n",
                  "lib/cmake/AOM/AOMConfig.cmake":b"cmake","lib/pkgconfig/aom.pc":b"pc",
                  "share/aom-profile":b"debug\n","share/libaom.lock.json":self.lock.read_bytes()}
        self.make_package()
        def verify(sdk,expect_manifest_sha256):
            if sdk!=self.sdk or expect_manifest_sha256!="a"*64:
                raise ValueError("SDK consommateur inconnu")
        self.enterContext(patch.dict(resolve.__globals__,{"ROOT":self.root,"SDK":{"verify":verify}}))

    def make_package(self):
        for prefix in (self.active,self.history):
            for key,value in self.files.items():
                p=prefix/key;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(value)
            manifest=prefix/"share/aom-artifacts.sha256"
            manifest.write_text("".join(f"{digest(prefix/key)}  ./{key}\n" for key in sorted(self.files)))
        self.record["families"][self.family]={"version":"3.15.3","source_lock_sha256":digest(self.lock),
            "source_revision":"e"*40,"profiles":{"debug":digest(manifest)}}
        self.proof.write_text(json.dumps(self.record))

    def test_exact_active_and_explicit_historical(self):
        self.assertEqual(resolve(self.sdk,self.family,"debug")["prefix"],str(self.active))
        self.assertEqual(resolve(self.sdk,self.family,"debug",self.history)["prefix"],str(self.history))
        self.assertEqual(json.loads((self.history/"share/libaom.lock.json").read_text())["sdk_manifest_sha256"],"historical")
        with self.assertRaisesRegex(ValueError,"étranger"):
            resolve(self.sdk,self.family,"debug",self.root/"wrong")

    def test_tampering_and_bad_profile(self):
        (self.active/"lib/libaom.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk,self.family,"debug")
        self.files["share/aom-profile"]=b"release\n";self.make_package()
        with self.assertRaisesRegex(ValueError,"profil"):
            resolve(self.sdk,self.family,"debug")

    def test_opusenc_closure_exact(self):
        self.family="libopusenc"
        self.lock=self.root/"toolchain/libopusenc.lock.json"
        self.active=self.root/"ps4-kit-libopusenc/active/debug"
        self.history=self.root/"ps4-kit-libopusenc"/("f"*40)/"debug"
        xiph=self.root/"ps4-kit-xiph/active/debug"
        opus=xiph/"opus/share/opus-artifacts.sha256"
        opus.parent.mkdir(parents=True)
        opus.write_text("inventaire Opus")
        expected=digest(opus)
        self.lock.write_text(json.dumps({"version":"0.3","opus_manifest_sha256":{"debug":expected}}))
        files={"include/opus/opusenc.h":b"header","lib/libopusenc.a":b"!<arch>\n",
               "lib/cmake/OpusEnc/OpusEncConfig.cmake":b"cmake","lib/pkgconfig/libopusenc.pc":b"pc",
               "share/libopusenc-profile":b"debug\n","share/libopusenc.lock.json":self.lock.read_bytes(),
               "share/libopusenc-opus.identity":expected.encode()+b"\n"}
        for prefix in (self.active,self.history):
            for name,data in files.items():
                target=prefix/name
                target.parent.mkdir(parents=True,exist_ok=True)
                target.write_bytes(data)
            manifest=prefix/"share/libopusenc-artifacts.sha256"
            manifest.write_text("".join(f"{digest(prefix/name)}  ./{name}\n" for name in sorted(files)))
        self.record["families"][self.family]={"version":"0.3","source_lock_sha256":digest(self.lock),
            "source_revision":"f"*40,"profiles":{"debug":digest(self.active/"share/libopusenc-artifacts.sha256")}}
        self.proof.write_text(json.dumps(self.record))
        def verify(root,mode,sdk):
            self.assertEqual((root,mode,sdk),(xiph,"debug",self.sdk))
        with patch.object(resolve.__globals__["runpy"],"run_path",return_value={"qualify":verify}):
            self.assertEqual(resolve(self.sdk,self.family,"debug")["opus_root"],str(xiph/"opus"))
            opus.write_text("inventaire divergent")
            with self.assertRaisesRegex(ValueError,"Fermeture Opus"):
                resolve(self.sdk,self.family,"debug")

    def test_sdk_and_source_proof_are_distinct(self):
        self.record["consumer_sdk_manifest_sha256"]="b"*64
        self.proof.write_text(json.dumps(self.record))
        with self.assertRaisesRegex(ValueError,"consommateur"):
            resolve(self.sdk,self.family,"debug")
        self.record["consumer_sdk_manifest_sha256"]="a"*64
        self.proof.write_text(json.dumps(self.record))
        self.lock.write_text("{}")
        with self.assertRaisesRegex(ValueError,"Source"):
            resolve(self.sdk,self.family,"debug")


if __name__=="__main__":
    unittest.main()
