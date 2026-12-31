#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API=runpy.run_path(str(Path(__file__).with_name("verify-xiph-provider.py")))
LOCK=json.loads((Path(__file__).with_name("xiph.lock.json")).read_text())


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fixture(root, mode="debug", wrong_dependency=False):
    specs={}
    for name,deps in API["DEPS"].items():
        share=root/name/"share"
        share.mkdir(parents=True)
        dependency_hashes={dep:specs[dep] for dep in deps}
        if name=="flac" and wrong_dependency:
            dependency_hashes["ogg"]="0"*64
        identity={"profile":mode, "sdk_manifest_sha256":"a"*64,
                  "source":{key:LOCK[name][key] for key in ("url","sha256","license_sha256")},
                  "dependencies":dependency_hashes}
        files={f"{name}-identity.json":json.dumps(identity).encode(),
               f"{name}-profile":(mode+"\n").encode()}
        for relative,data in files.items():
            (share/relative).write_bytes(data)
        manifest="".join(sha(data)+"  ./share/"+relative+"\n" for relative,data in sorted(files.items())).encode()
        (share/(name+"-artifacts.sha256")).write_bytes(manifest)
        specs[name]=sha(manifest)


class XiphTests(unittest.TestCase):
    def test_exact_profiles_and_dependencies(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            fixture(root)
            self.assertEqual(API["verify"](root,"debug"),15)
            with self.assertRaises(ValueError):
                API["verify"](root,"release")
            (root/"ogg/share/ogg-profile").write_text("release\n")
            with self.assertRaises(ValueError):
                API["verify"](root,"debug")

    def test_declared_dependency_or_extra_file_refused(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            fixture(root,wrong_dependency=True)
            with self.assertRaises(ValueError):
                API["verify"](root,"debug")
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            fixture(root)
            (root/"unknown").write_text("unexpected")
            with self.assertRaises(ValueError):
                API["verify"](root,"debug")


if __name__=="__main__":
    unittest.main()
