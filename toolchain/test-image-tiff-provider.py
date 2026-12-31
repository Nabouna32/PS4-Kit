#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import re
import struct
import zlib
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("image-tiff-provider.py")))
resolve=API["resolve"]
closure=API["CLOSURE"]["resolve"]
FAMILIES=API["CLOSURE"]["FAMILIES"]


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class TiffProvider(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit"
        self.toolchain=self.root/"toolchain"
        self.toolchain.mkdir()
        for relative in ("lib/libz.a","include/zlib.h","include/zconf.h","sdk-manifest.json"):
            f=self.sdk/relative
            f.parent.mkdir(parents=True,exist_ok=True)
            f.write_text(relative)
        self.identity=["version 1.4"]+[f"{checksum(self.sdk/f)}  {f}" for f in
                                      ("lib/libz.a","include/zlib.h","include/zconf.h")]
        self.old=self.toolchain/"libtiff.lock.json"
        self.old.write_text(json.dumps({"providers":{name:{"version":"1"} for name in FAMILIES}}))
        self.active=self.toolchain/"libtiff-active-providers.json"
        self.proof=self.toolchain/"libtiff-active-artifacts.json"
        self.prefix=self.root/"ps4-kit-libtiff/active/debug"
        self.roots={}
        self.providers={}
        for name,family in FAMILIES.items():
            root=self.root/("ps4-kit-"+family)/"active/debug"
            data={f"share/{name}-profile":"debug\n",f"lib/{name}.a":"fixture"}
            if name=="libjpeg-turbo":
                data["share/libjpeg-turbo-zlib.identity"]="\n".join(self.identity)+"\n"
            manifest=self.package(root,name,data)
            self.roots[name]=root
            self.providers[name]={"family":family,"version":"1","manifest_sha256":manifest}
        self.active.write_text(json.dumps({"schema_version":1,
            "source_lock_sha256":checksum(self.old),"sdk_manifest_sha256":"a"*64,
            "profiles":{"debug":self.providers}}))
        self.make_tiff()
        self.sdk_verification=[]
        ctx=patch.dict(closure.__globals__,{"ROOT":self.root,"SDK":{
            "verify":lambda sdk,**args:self.sdk_verification.append((sdk,args))}})
        ctx.start()
        self.addCleanup(ctx.stop)
        ctx=patch.dict(resolve.__globals__,{"ROOT":self.root})
        ctx.start()
        self.addCleanup(ctx.stop)

    def package(self,root,name,files):
        for relative,content in files.items():
            path=root/relative
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text(content)
        manifest=root/"share"/(name+"-artifacts.sha256")
        manifest.write_text("".join(checksum(root/relative)+"  "+relative+"\n"
                                     for relative in sorted(files)))
        return checksum(manifest)

    def make_tiff(self,profile="core",identity=None):
        rows=self.identity+[f'{name} 1 {row["manifest_sha256"]}'
                            for name,row in self.providers.items()]
        data={"share/libtiff-profile":"debug\n",
              "share/libtiff-feature-profile":profile+"\n",
              "share/libtiff.lock.json":self.old.read_text(),
              "share/libtiff-active-providers.json":self.active.read_text(),
              "share/libtiff-providers.identity":"\n".join(rows if identity is None else identity)+"\n",
              "lib/libtiff.a":"fixture"}
        manifest=self.package(self.prefix,"libtiff",data)
        self.proof.write_text(json.dumps({"schema_version":1,
            "provider_lock_sha256":checksum(self.active),"profiles":{"debug":manifest}}))

    def rich_fixture(self):
        old=json.loads(self.old.read_text())
        old["providers"].update({name:{"version":"1"} for name in ("lerc","libdeflate")})
        self.old.write_text(json.dumps(old))
        base=json.loads(self.active.read_text())
        base["source_lock_sha256"]=checksum(self.old)
        self.active.write_text(json.dumps(base))
        rich=self.toolchain/"libtiff-rich-active-providers.json"
        families={}
        candidates={}
        for name in ("lerc","libdeflate"):
            revision="b"*40
            path=self.root/("ps4-kit-"+name)/revision/"debug"
            manifest=self.package(path,name,{f"share/{name}-profile":"debug\n",f"lib/{name}.a":"fixture"})
            families[name]={"version":"1","historical_revision":revision,"profiles":{"debug":manifest}}
            candidates[name]=path
        rich.write_text(json.dumps({"schema_version":1,"core_provider_lock_sha256":checksum(self.active),
                                    "families":families}))
        return rich,candidates

    def test_rich_explicit_candidate_and_active(self):
        rich,candidates=self.rich_fixture()
        with self.assertRaises((ValueError,OSError)):
            closure(self.sdk,"debug",rich=True)
        explicit={**self.roots,**candidates}
        self.assertEqual(len(closure(self.sdk,"debug",explicit,True)["roots"]),6)
        with self.assertRaisesRegex(ValueError,"incomplète"):
            closure(self.sdk,"debug",self.roots,True)
        with self.assertRaisesRegex(ValueError,"candidat différent"):
            closure(self.sdk,"debug",{**explicit,"lerc":self.root/"wrong"},True)
        for name,path in candidates.items():
            dest=path.parent.parent/"active/debug"
            dest.parent.mkdir()
            path.rename(dest)
        data=closure(self.sdk,"debug",rich=True)
        self.assertEqual(len(data["roots"]),6)
        self.assertEqual(len(closure(self.sdk,"debug")["roots"]),4)
        prefix=self.root/"ps4-kit-libtiff-rich/active/debug"
        package={"share/libtiff-profile":"debug\n","share/libtiff-feature-profile":"rich\n",
                 "share/libtiff.lock.json":self.old.read_text(),
                 "share/libtiff-active-providers.json":self.active.read_text(),
                 "share/libtiff-rich-active-providers.json":rich.read_text(),
                 "share/libtiff-providers.identity":"\n".join(data["identity"])+"\n",
                 "lib/libtiff.a":"fixture"}
        manifest=self.package(prefix,"libtiff",package)
        proof=self.toolchain/"libtiff-rich-active-artifacts.json"
        proof.write_text(json.dumps({"schema_version":1,"provider_lock_sha256":checksum(rich),
                                     "profiles":{"debug":manifest}}))
        self.assertEqual(resolve(self.sdk,"debug",rich=True)["prefix"],str(prefix))
        with self.assertRaises((ValueError,OSError)):
            resolve(self.sdk,"debug",prefix)
        package["share/libtiff-feature-profile"]="core\n"
        manifest=self.package(prefix,"libtiff",package)
        proof.write_text(json.dumps({"schema_version":1,"provider_lock_sha256":checksum(rich),
                                     "profiles":{"debug":manifest}}))
        with self.assertRaisesRegex(ValueError,"paquet TIFF"):
            resolve(self.sdk,"debug",rich=True)

    def test_rich_refuse_wrong_version_and_overlay(self):
        rich,candidates=self.rich_fixture()
        values=json.loads(rich.read_text())
        values["families"]["lerc"]["version"]="2"
        rich.write_text(json.dumps(values))
        with self.assertRaisesRegex(ValueError,"Version TIFF riche"):
            closure(self.sdk,"debug",{**self.roots,**candidates},True)
        values["families"]["lerc"]["version"]="1"
        values["core_provider_lock_sha256"]="c"*64
        rich.write_text(json.dumps(values))
        with self.assertRaisesRegex(ValueError,"riche non attestée"):
            closure(self.sdk,"debug",{**self.roots,**candidates},True)

    def test_original_deflate_fixture(self):
        source=Path(__file__).resolve().parents[1]/"samples/image/probe.h"
        payload=source.read_text().split("static int check_tiff(void)")[1].split("};",1)[0]
        image=bytes(int(v,16) for v in re.findall(r"0x[0-9a-f]{2}",payload))
        self.assertEqual(len(image),170)
        self.assertEqual(image[:8],b"II*"+bytes((0,8,0,0,0)))
        count,=struct.unpack_from("<H",image,8)
        tags={tag:(kind,num,value) for tag,kind,num,value in
              (struct.unpack_from("<HHII",image,10+i*12) for i in range(count))}
        self.assertEqual(tags[256],(4,1,2))
        self.assertEqual(tags[257],(4,1,2))
        self.assertEqual(tags[259],(3,1,8))
        off=tags[273][2]
        size=tags[279][2]
        self.assertEqual(zlib.decompress(image[off:off+size]),
                         bytes((255,0,0,0,255,0,0,0,255,32,115,206)))

    def test_exact_closure(self):
        result=resolve(self.sdk,"debug")
        self.assertEqual(result["prefix"],str(self.prefix))
        self.assertEqual(result["roots"],{n:str(p) for n,p in self.roots.items()})
        self.assertIn(str(self.sdk/"lib/libz.a"),result["inputs"])
        self.assertIn(str(self.prefix/"lib/libtiff.a"),result["inputs"])
        self.assertEqual(self.sdk_verification,[(self.sdk,{"expect_manifest_sha256":"a"*64})])

    def test_refuse_wrong_tiff_profile_and_identity(self):
        self.make_tiff("rich")
        with self.assertRaisesRegex(ValueError,"paquet TIFF"):
            resolve(self.sdk,"debug")
        self.make_tiff(identity=["unattested"])
        with self.assertRaisesRegex(ValueError,"paquet TIFF"):
            resolve(self.sdk,"debug")

    def test_refuse_wrong_dependency_or_source(self):
        with self.assertRaisesRegex(ValueError,"préfixe actif"):
            closure(self.sdk,"debug",{**self.roots,"xz":self.root/"elsewhere"})
        (self.roots["xz"]/"lib/xz.a").write_text("wrong")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")
        self.old.write_text("{}")
        with self.assertRaisesRegex(ValueError,"source TIFF"):
            resolve(self.sdk,"debug")

    def test_refuse_wrong_zlib_identity(self):
        (self.sdk/"lib/libz.a").write_text("wrong")
        with self.assertRaisesRegex(ValueError,"zlib/libjpeg"):
            resolve(self.sdk,"debug")

    def test_refuse_extra_file_or_sdk_error(self):
        (self.prefix/"unattested").touch()
        with self.assertRaises(ValueError):
            resolve(self.sdk,"debug")
        def fail(*args,**kwargs):
            raise ValueError("SDK différent")
        with patch.dict(closure.__globals__,{"SDK":{"verify":fail}}):
            with self.assertRaisesRegex(ValueError,"SDK différent"):
                resolve(self.sdk,"debug")


if __name__=="__main__":
    unittest.main()
