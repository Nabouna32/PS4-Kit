#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import copy
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def encoded(value):
    return (json.dumps(value, indent=2) + "\n").encode()


def sha(value):
    return hashlib.sha256(value).hexdigest()


class DeltaTests(unittest.TestCase):
    def setUp(self):
        self.old = {"schema_version": 2, "name": "PS4 Kit", "kit_commit": "a"*40,
                    "files": {"lib/libc.a": {"sha256": "1"*64, "executable": False}},
                    "abi": "known"}
        self.new = copy.deepcopy(self.old)
        self.new["kit_commit"] = "b"*40
        self.add = {"include/ps4-kit/new_api.hpp": {"sha256": "2"*64, "executable": False}}
        self.new["files"].update(copy.deepcopy(self.add))
        self.proof = {"schema_version": 1,
                      "reference": {"commit":"a"*40,"manifest_sha256":sha(encoded(self.old))},
                      "candidate": {"commit":"b"*40,"manifest_sha256":sha(encoded(self.new))},
                      "added": self.add, "unchanged_files": 1}

    def verify(self, repin=False):
        if repin:
            self.proof["candidate"]["manifest_sha256"] = sha(encoded(self.new))
        API["prove_delta"](encoded(self.new), self.proof,
                           self.proof["reference"]["manifest_sha256"],
                           self.proof["candidate"]["manifest_sha256"])

    def test_derive_exact_delta(self):
        self.assertEqual(API["derive_delta"](encoded(self.old),encoded(self.new)),self.proof)

    def test_derive_refuses_nonadditive(self):
        variants=[]
        added=copy.deepcopy(self.new);added["files"]["lib/foo.a"]={"sha256":"3"*64,"executable":False};variants.append(added)
        changed=copy.deepcopy(self.new);changed["files"]["lib/libc.a"]["sha256"]="3"*64;variants.append(changed)
        removed=copy.deepcopy(self.new);del removed["files"]["lib/libc.a"];variants.append(removed)
        metadata=copy.deepcopy(self.new);metadata["abi"]="changed";variants.append(metadata)
        executable=copy.deepcopy(self.new);executable["files"]["include/ps4-kit/new_api.hpp"]["executable"]=True;variants.append(executable)
        same_commit=copy.deepcopy(self.new);same_commit["kit_commit"]=self.old["kit_commit"];variants.append(same_commit)
        for value in variants:
            with self.subTest(value=value),self.assertRaises(ValueError):
                API["derive_delta"](encoded(self.old),encoded(value))
        with self.assertRaises(ValueError):
            API["derive_delta"](json.dumps(self.old).encode(),encoded(self.new))

    def test_provider_recipe_exact_and_additive(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            sdk=root/"sdk";sdk.mkdir()
            manifest=sdk/"sdk-manifest.json"
            recipe=root/"recipe.json"
            rule={k:v for k,v in self.proof.items() if k!="candidate"}
            recipe.write_bytes(encoded({"schema_version":1,"rules":[rule]}))
            calls=[]
            def verify(path, *, expect_manifest_sha256):
                calls.append(expect_manifest_sha256)
                if sha(manifest.read_bytes())!=expect_manifest_sha256:
                    raise ValueError("identity")
                return "inventory OK"
            manifest.write_bytes(encoded(self.old))
            self.assertEqual(API["verify_provider_sdk"](sdk,sha(encoded(self.old)),verify,recipe),"inventory OK")
            self.assertEqual(calls,[sha(encoded(self.old))])
            manifest.write_bytes(encoded(self.new))
            self.assertEqual(API["verify_provider_sdk"](sdk,sha(encoded(self.old)),verify,recipe),"inventory OK")
            self.assertEqual(calls[-1],sha(encoded(self.new)))
            self.new["kit_commit"]="c"*40
            manifest.write_bytes(encoded(self.new))
            self.assertEqual(API["verify_provider_sdk"](sdk,sha(encoded(self.old)),verify,recipe),"inventory OK")
            # Un ajout non attesté, une archive modifiée, une preuve liée à
            # une autre origine, ou un inventaire physique refusé restent bloqués.
            self.new["files"]["lib/libc.a"]["sha256"]="3"*64
            manifest.write_bytes(encoded(self.new))
            with self.assertRaises(ValueError):
                API["verify_provider_sdk"](sdk,sha(encoded(self.old)),verify,recipe)
            self.new["files"]["lib/libc.a"]["sha256"]="1"*64
            manifest.write_bytes(encoded(self.new))
            with self.assertRaises(ValueError):
                API["verify_provider_sdk"](sdk,"f"*64,verify,recipe)
            def invalid(*args,**kwargs): raise ValueError("inventory refused")
            with self.assertRaisesRegex(ValueError,"inventory refused"):
                API["verify_provider_sdk"](sdk,sha(encoded(self.old)),invalid,recipe)

    def test_exact_delta(self):
        self.verify()

    def test_existing_archive_changed(self):
        self.new["files"]["lib/libc.a"]["sha256"] = "3"*64
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_abi_changed(self):
        self.new["abi"] = "changed"
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_unknown_addition(self):
        self.new["files"]["lib/foo.a"] = {"sha256": "3"*64, "executable": False}
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_tampered_header(self):
        self.new["files"]["include/ps4-kit/new_api.hpp"]["sha256"] = "3"*64
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_unpinned_candidate(self):
        self.new["kit_commit"] = "c"*40
        with self.assertRaises(ValueError):
            self.verify()


@unittest.skipUnless(shutil.which("cmake"), "CMake hôte requis")
class CMakeAdmissionTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.sdk = self.root / "sdk"
        verifier = self.sdk / "bin/verify-orbis-sdk.py"
        verifier.parent.mkdir(parents=True)
        # Témoin de l'appel CMake ; le vrai inventaire est testé séparément
        # avec les exports du Kit.
        verifier.write_text("raise SystemExit(0)\n")
        old = {"schema_version": 2, "name": "PS4 Kit", "kit_commit": "a"*40,
               "files": {"bin/verify-orbis-sdk.py":
                         {"sha256": sha(verifier.read_bytes()), "executable": False}}}
        new = copy.deepcopy(old)
        new["kit_commit"] = "b"*40
        additions = {"include/ps4-kit/new_api.h": {"sha256":"2"*64,"executable":False}}
        new["files"].update(additions)
        self.old = sha(encoded(old))
        self.new = sha(encoded(new))
        (self.sdk/"sdk-manifest.json").write_bytes(encoded(new))
        self.proof = self.root/"proof.json"
        self.proof.write_bytes(encoded({"schema_version":1,
            "reference":{"commit":"a"*40,"manifest_sha256":self.old},
            "candidate":{"commit":"b"*40,"manifest_sha256":self.new},
            "added":additions,"unchanged_files":1}))
        self.proof_sha = sha(self.proof.read_bytes())
        self.helper = Path(__file__).with_name("ps4-kit-sdk-compatibility.cmake").resolve()

    def cmake(self, built, expected, proof, proof_sha):
        script = self.root/"test.cmake"
        script.write_text(
            'cmake_minimum_required(VERSION 3.17)\n'
            f'set(PS4_KIT_EXPECTED_MANIFEST_SHA256 "{expected}")\n'
            f'set(PS4_KIT_ADDITIVE_PROOF "{proof}")\n'
            f'set(PS4_KIT_ADDITIVE_PROOF_SHA256 "{proof_sha}")\n'
            f'include("{self.helper}")\n'
            f'ps4_kit_require_compatible_sdk("{self.sdk}" "{built}")\n')
        return subprocess.run(["cmake","-P",str(script)], capture_output=True, text=True)

    def test_exact(self):
        self.assertEqual(self.cmake(self.new,self.new,"","").returncode,0)

    def test_additive(self):
        self.assertEqual(self.cmake(self.old,self.new,self.proof,self.proof_sha).returncode,0)

    def test_without_proof(self):
        self.assertNotEqual(self.cmake(self.old,self.new,"","").returncode,0)

    def test_proof_tampered(self):
        self.assertNotEqual(self.cmake(self.old,self.new,self.proof,"0"*64).returncode,0)

    def test_sdk_unlocked(self):
        self.assertNotEqual(self.cmake(self.old,"0"*64,self.proof,self.proof_sha).returncode,0)

    def test_verifier_tampered(self):
        (self.sdk/"bin/verify-orbis-sdk.py").write_text("raise SystemExit(99)\n")
        self.assertNotEqual(self.cmake(self.old,self.new,self.proof,self.proof_sha).returncode,0)


if __name__ == "__main__":
    unittest.main()
