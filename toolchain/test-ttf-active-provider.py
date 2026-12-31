#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("ttf-active-provider.py")))
resolve=API["resolve"]


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class TtfProvider(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.sdk=self.root/"ps4-kit"
        for relative in ("lib/libz.a","include/zlib.h","include/zconf.h","sdk-manifest.json"):
            f=self.sdk/relative
            f.parent.mkdir(parents=True,exist_ok=True)
            f.write_text(relative)
        self.pair=self.root/"ps4-kit-freetype-rich/active/debug"
        self.toolchain=self.root/"toolchain"
        self.toolchain.mkdir()
        self.proof=self.toolchain/"ttf-active-providers.json"
        self.dependencies={}
        self.dep_lines=[]
        for name in ("bzip2","libpng","brotli"):
            prefix=self.root/("ps4-kit-"+name)/"active/debug"
            sha=self.package(prefix,name,{f"share/{name}-profile":"debug\n"})
            self.dependencies[name]=sha
            self.dep_lines.extend(("debug",sha+"  "+name+"-artifacts.sha256"))
        self.make_pair()
        ctx=patch.dict(resolve.__globals__,{"ROOT":self.root,"SDK":{"verify":lambda *a,**kw:None}})
        ctx.start()
        self.addCleanup(ctx.stop)

    def package(self,prefix,name,data):
        for file,content in data.items():
            path=prefix/file
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text(content)
        manifest=prefix/"share"/(name+"-artifacts.sha256")
        manifest.write_text("".join(checksum(prefix/f)+"  "+f+"\n" for f in sorted(data)))
        return checksum(manifest)

    def make_pair(self,ft_profile="rich-final",bad_deps=False):
        zlib=["version 1.4"]+[f"{checksum(self.sdk/f)}  {f}" for f in
                              ("lib/libz.a","include/zlib.h","include/zconf.h")]
        specs={}
        for name,profile in (("harfbuzz","ft-bootstrap-build"),("freetype",ft_profile)):
            deps=list(self.dep_lines)
            if name=="freetype":
                deps.append(specs["harfbuzz/share/harfbuzz-artifacts.sha256"]+"  harfbuzz-artifacts.sha256")
                if bad_deps:
                    deps[-1]="wrong"
            content={f"share/{name}-profile":"debug\n",
                     f"share/{name}-feature-profile":profile+"\n",
                     f"share/{name}-zlib.identity":"\n".join(zlib)+"\n",
                     f"share/{name}-dependencies.sha256":"\n".join(deps)+"\n"}
            specs[f"{name}/share/{name}-artifacts.sha256"]=self.package(self.pair/name,name,content)
        pair=self.pair/"pair.sha256"
        pair.write_text("".join(specs[path]+"  "+path+"\n" for path in sorted(specs)))
        self.proof.write_text(json.dumps({"schema_version":1,"sdk_manifest_sha256":"a"*64,
            "profiles":{"debug":{"pair_sha256":checksum(pair),"packages":specs,
                                  "dependencies":self.dependencies}}}))

    def test_exact_pair(self):
        result=resolve(self.sdk,"debug")
        self.assertEqual(result["roots"]["freetype"],str(self.pair/"freetype"))
        self.assertIn(str(self.pair/"pair.sha256"),result["inputs"])

    def test_refuse_ft_profile_and_mismatched_closure(self):
        self.make_pair(ft_profile="bootstrap")
        with self.assertRaisesRegex(ValueError,"Fermeture de polices"):
            resolve(self.sdk,"debug")
        self.make_pair(bad_deps=True)
        with self.assertRaisesRegex(ValueError,"Dépendances de polices"):
            resolve(self.sdk,"debug")

    def test_refuse_extra_file_or_sdk_identity(self):
        extra=self.pair/"unattested"
        extra.touch()
        with self.assertRaisesRegex(ValueError,"Inventaire"):
            resolve(self.sdk,"debug")
        extra.unlink()
        (self.sdk/"lib/libz.a").write_text("different")
        with self.assertRaisesRegex(ValueError,"Fermeture de polices"):
            resolve(self.sdk,"debug")


if __name__=="__main__":
    unittest.main()
