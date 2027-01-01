#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API=runpy.run_path(str(Path(__file__).with_name("verify-xiph-provider.py")))
LOCK=json.loads((Path(__file__).with_name("xiph.lock.json")).read_text())


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fixture(root, mode="debug", wrong_dependency=False, source="a"*64):
    specs={}
    for name,deps in API["DEPS"].items():
        share=root/name/"share"
        share.mkdir(parents=True)
        dependency_hashes={dep:specs[dep] for dep in deps}
        if name=="flac" and wrong_dependency:
            dependency_hashes["ogg"]="0"*64
        identity={"profile":mode, "sdk_manifest_sha256":source,
                  "source":{key:LOCK[name][key] for key in ("url","sha256","license_sha256")},
                  "dependencies":dependency_hashes}
        files={f"{name}-identity.json":json.dumps(identity).encode(),
               f"{name}-profile":(mode+"\n").encode()}
        for relative,data in files.items():
            (share/relative).write_bytes(data)
        manifest="".join(sha(data)+"  ./share/"+relative+"\n" for relative,data in sorted(files.items())).encode()
        (share/(name+"-artifacts.sha256")).write_bytes(manifest)
        specs[name]=sha(manifest)

    return {f"{name}/share/{name}-artifacts.sha256":digest for name,digest in specs.items()}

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


    def test_exact_consumer_and_relocated_historical_inventory(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp).resolve()
            sdk=root/"sdk"
            sdk.mkdir()
            manifest=sdk/"sdk-manifest.json"
            manifest.write_bytes(b"fixture-sdk")
            consumer=sha(manifest.read_bytes())
            source="a"*64
            provider=root/"provider"
            specs=fixture(provider,source=source)
            proof={"source_sdk_manifest_sha256":source,
                   "consumer_sdk_manifest_sha256":consumer}
            qualify=API["qualify"]
            with patch.dict(qualify.__globals__,{"SDK":{"verify":lambda *a,**kw: None},
                                                "historical_specs":lambda mode:(proof,specs)}):
                self.assertEqual(qualify(provider,"debug",sdk),15)
                proof["consumer_sdk_manifest_sha256"]="f"*64
                with self.assertRaisesRegex(ValueError,"non attestée"):
                    qualify(provider,"debug",sdk)
                proof["consumer_sdk_manifest_sha256"]=consumer
                specs["ogg/share/ogg-artifacts.sha256"]="f"*64
                with self.assertRaisesRegex(ValueError,"Manifeste différent"):
                    qualify(provider,"debug",sdk)
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp).resolve()
            sdk=root/"sdk"
            sdk.mkdir()
            manifest=sdk/"sdk-manifest.json"
            manifest.write_bytes(b"fixture-sdk2")
            provider=root/"provider"
            fixture(provider,source=sha(manifest.read_bytes()))
            qualify=API["qualify"]
            with patch.dict(qualify.__globals__,{"SDK":{"verify":lambda *a,**kw: None}}):
                self.assertEqual(qualify(provider,"debug",sdk),15)


    def test_same_abi_not_same_sdk_commit(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp).resolve()
            sdk=root/"sdk"; sdk.mkdir()
            manifest=sdk/"sdk-manifest.json"
            manifest.write_bytes(b"new documentation commit")
            provider=root/"provider"
            source="a"*64
            specs=fixture(provider,source=source)
            actual={"runtime_lock_sha256":"b"*64,"openorbis_sha256":"c"*64,
                    "prepared_runtime":{"llvm_archive_sha256":"d"*64}}
            proof={"source_sdk_manifest_sha256":source,"consumer_sdk_manifest_sha256":"e"*64,
                   "consumer_abi":API["abi_contract"](actual)}
            qualify=API["qualify"]
            with patch.dict(qualify.__globals__,{"SDK":{"verify":lambda *a,**kw: actual},
                                                "historical_specs":lambda mode:(proof,specs)}):
                self.assertEqual(qualify(provider,"debug",sdk),15)
                actual["runtime_lock_sha256"]="f"*64
                with self.assertRaisesRegex(ValueError,"Contrat ABI Xiph différent"):
                    qualify(provider,"debug",sdk)


if __name__=="__main__":
    unittest.main()
