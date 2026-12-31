#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("flatbuffers-active-provider.py")))
resolve=API["resolve"]
FAMILY="flatbuffers-piers"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class FlatBuffers(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit"
        self.sdk.mkdir()
        self.toolchain=self.root/"toolchain"
        self.toolchain.mkdir()
        self.lock=self.toolchain/"flatbuffers-piers.lock.json"
        self.lock.write_text(json.dumps({"version":"23.3.3"}))
        self.proof=self.toolchain/"flatbuffers-piers-artifacts.json"
        self.host=self.root/("ps4-kit-"+FAMILY)/"active/host"
        self.target=self.root/("ps4-kit-"+FAMILY)/"active/debug"
        self.base={"include/flatbuffers/base.h":"base",
                   "include/flatbuffers/flatbuffers.h":"header",
                   "lib/cmake/flatbuffers/flatbuffers-config.cmake":"config",
                   "lib/pkgconfig/flatbuffers.pc":"pc",
                   "lib/pkgconfig/flatbuffers-headers.pc":"pc",
                   "share/flatbuffers.lock.json":self.lock.read_text()}
        self.make_proof()
        ctx=patch.dict(resolve.__globals__,{"ROOT":self.root,"SDK":{"verify":lambda sdk: None}})
        ctx.start()
        self.addCleanup(ctx.stop)

    def package(self,root,profile,files):
        for name,value in {**self.base,**files,"share/flatbuffers-profile":profile+"\n"}.items():
            f=root/name
            f.parent.mkdir(parents=True,exist_ok=True)
            f.write_text(value)
        if profile=="host": (root/"bin/flatc").chmod(0o755)
        manifest=root/"share/flatbuffers-artifacts.sha256"
        manifest.write_text("".join(digest(p)+"  ./"+p.relative_to(root).as_posix()+"\n"
                                     for p in sorted(root.rglob("*")) if p.is_file() and p!=manifest))
        return digest(manifest)

    def make_proof(self,extra=None):
        host=self.package(self.host,"host",{"bin/flatc":"not executed","lib/libflatbuffers.a":"fixture"})
        debug=self.package(self.target,"debug",extra or {})
        self.proof.write_text(json.dumps({"schema_version":1,
            "source_lock_sha256":digest(self.lock),"profiles":{"host":host,"debug":debug},
            "flatc_sha256":digest(self.host/"bin/flatc")}))

    def test_exact_host_and_headers(self):
        d=resolve(self.sdk,FAMILY,"debug")
        self.assertEqual(d["host_root"],str(self.host))
        self.assertEqual(d["flatc_sha256"],digest(self.host/"bin/flatc"))
        self.assertEqual(d["version"],"23.3.3")
        with self.assertRaises(ValueError):
            resolve(self.sdk,FAMILY,"host")

    def test_refuse_tampering_and_source(self):
        f=self.host/"bin/flatc"
        f.write_text("changed")
        with self.assertRaises(ValueError):
            resolve(self.sdk,FAMILY,"debug")
        self.make_proof()
        self.lock.write_text("{}")
        with self.assertRaisesRegex(ValueError,"Identité"):
            resolve(self.sdk,FAMILY,"debug")

    def test_refuse_mismatched_runtime_and_parser(self):
        self.make_proof({"include/flatbuffers/base.h":"different"})
        with self.assertRaisesRegex(ValueError,"hôte/cible"):
            resolve(self.sdk,FAMILY,"debug")
        self.make_proof({"lib/libflatbuffers.a":"unexpected"})
        with self.assertRaisesRegex(ValueError,"parser"):
            resolve(self.sdk,FAMILY,"debug")


if __name__=="__main__":
    unittest.main()
