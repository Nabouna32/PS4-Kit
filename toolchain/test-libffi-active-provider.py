#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("libffi-active-provider.py")))
resolve=API["resolve"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Libffi(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit";self.sdk.mkdir()
        (self.root/"toolchain").mkdir()
        self.patch=self.root/"toolchain/libffi-3.8.3-orbis-call-only.patch"
        self.patch.write_bytes(b"fixture")
        self.proof=self.root/"toolchain/libffi-active.lock.json"
        self.p=self.root/"ps4-kit-libffi/active/debug"
        self.files={"include/ffi.h":b"header","include/ffitarget.h":b"#define FFI_CLOSURES 0\n",
                  "lib/libffi.a":b"!<arch>\n","lib/pkgconfig/libffi.pc":b"pc",
                  "lib/cmake/libffi/libffi-config.cmake":b"cmake",
                  "share/libffi-profile":b"debug\n","share/libffi-capability":b"call-only\n",
                  "share/libffi-source.sha256":b"source","share/libffi-3.8.3-orbis-call-only.patch":self.patch.read_bytes(),
                  "share/licenses/libffi-LICENSE":b"notice"}
        self.pack()
        def verify(sdk,expect_manifest_sha256):
            if sdk!=self.sdk or expect_manifest_sha256!="a"*64:raise ValueError("SDK différent")
        self.enterContext(patch.dict(resolve.__globals__,{"ROOT":self.root,"SDK":{"verify":verify}}))

    def pack(self):
        for name,value in self.files.items():
            f=self.p/name;f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(value)
        manifest=self.p/"share/libffi-artifacts.sha256"
        manifest.write_text("".join(f"{digest(self.p/name)}  ./{name}\n" for name in sorted(self.files)))
        self.proof.write_text(json.dumps({"schema_version":1,"version":"3.8.3","capability":"call-only",
             "consumer_sdk_manifest_sha256":"a"*64,"source_revision":"b"*40,"patch_sha256":digest(self.patch),
             "source_notice_sha256":digest(self.p/"share/libffi-source.sha256"),
             "license_sha256":digest(self.p/"share/licenses/libffi-LICENSE"),"profiles":{"debug":digest(manifest)}}))

    def test_exact_and_wrong_path(self):
        self.assertEqual(resolve(self.sdk,"debug")["capability"],"call-only")
        with self.assertRaisesRegex(ValueError,"étranger"):
            resolve(self.sdk,"debug",self.root/"other")

    def test_no_closure_even_with_valid_inventory(self):
        self.files["include/ffitarget.h"]=b"#define FFI_CLOSURES 1\n";self.pack()
        with self.assertRaisesRegex(ValueError,"appel-only"):
            resolve(self.sdk,"debug")
        self.files["include/ffitarget.h"]=b"#define FFI_CLOSURES 0\n"
        self.files["share/libffi-capability"]=b"callbacks-host\n";self.pack()
        with self.assertRaisesRegex(ValueError,"appel-only"):
            resolve(self.sdk,"debug")

    def test_tampering(self):
        (self.p/"lib/libffi.a").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")


if __name__=="__main__":
    unittest.main()
