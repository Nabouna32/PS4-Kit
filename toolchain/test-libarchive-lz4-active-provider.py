#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("libarchive-lz4-active-provider.py")))
resolve=API["resolve"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class LibArchive(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit"
        self.sdk.mkdir()
        (self.root/"toolchain").mkdir()
        self.lock=self.root/"toolchain/libarchive.lock.json"
        self.lock.write_text('{"version":"3.8.12"}')
        for key in ("lib/libz.a","include/zlib.h","include/zconf.h"):
            p=self.sdk/key;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(key)
        self.zlib="version 1.4\n"+"".join(digest(self.sdk/key)+"  "+key+"\n"
                          for key in ("lib/libz.a","include/zlib.h","include/zconf.h"))
        self.deps={}
        for name,family in API["DEPS"].items():
            prefix=self.root/("ps4-kit-"+family)/"active/debug"
            data={"lib/"+API["ARCHIVES"][name]:b"fixture","share/"+name+"-profile":b"debug\n"}
            self.deps[name]=self.package(prefix,name,data)
        self.prefix=self.root/"ps4-kit-libarchive-lz4/active/debug"
        self.files={"include/archive.h":b"header","include/archive_entry.h":b"header",
              "lib/libarchive.a":b"!<arch>\n","lib/cmake/LibArchive/LibArchiveConfig.cmake":b"cmake",
              "lib/pkgconfig/libarchive.pc":b"pc","share/libarchive-profile":b"debug\n",
              "share/libarchive-feature-profile":b"lz4\n",
              "share/libarchive.lock.json":self.lock.read_bytes(),
              "share/libarchive-dependencies.sha256":"".join(h+"  "+n+"-artifacts.sha256\n" for n,h in self.deps.items()).encode(),
              "share/libarchive-zlib.identity":self.zlib.encode()}
        self.make_package()
        self.enterContext(patch.dict(resolve.__globals__,{"ROOT":self.root,
                                                          "SDK":{"verify":lambda *_args,**_kwargs:None}}))

    def package(self,prefix,name,files):
        for key,value in files.items():
            p=prefix/key;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(value)
        manifest=prefix/"share"/(name+"-artifacts.sha256")
        manifest.write_text("".join(f"{digest(prefix/key)}  ./{key}\n" for key in sorted(files)))
        return digest(manifest)

    def make_package(self):
        d=self.package(self.prefix,"libarchive",self.files)
        (self.root/"toolchain/libarchive-lz4-active-providers.json").write_text(json.dumps({
            "schema_version":1,"version":"3.8.12","source_lock_sha256":digest(self.lock),
            "sdk_manifest_sha256":"a"*64,"profiles":{"debug":d}}))

    def test_exact_closure(self):
        result=resolve(self.sdk,"debug")
        self.assertEqual(result["prefix"],str(self.prefix))
        self.assertEqual(set(result["roots"]),set(API["DEPS"]))
        self.assertTrue(result["roots"]["lz4"].endswith("ps4-kit-lz4/active/debug"))

    def test_tampered_dependency_and_zlib(self):
        archive=Path(self.root/"ps4-kit-lz4/active/debug/lib/liblz4.a")
        archive.write_text("changed")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")
        archive.write_bytes(b"fixture")
        (self.sdk/"lib/libz.a").write_text("wrong")
        with self.assertRaisesRegex(ValueError,"zlib"):
            resolve(self.sdk,"debug")

    def test_wrong_feature_or_missing_dependency(self):
        self.files["share/libarchive-feature-profile"]=b"core\n"
        self.make_package()
        with self.assertRaisesRegex(ValueError,"profil"):
            resolve(self.sdk,"debug")
        self.files["share/libarchive-feature-profile"]=b"lz4\n"
        self.files["share/libarchive-dependencies.sha256"]=b""
        self.make_package()
        with self.assertRaisesRegex(ValueError,"Fermeture"):
            resolve(self.sdk,"debug")


if __name__=="__main__":
    unittest.main()
