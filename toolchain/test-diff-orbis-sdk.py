#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import subprocess
import unittest

here = Path(__file__).resolve().parent
api = runpy.run_path(str(here / "diff-orbis-sdk.py"))
compare = api["compare"]
additive_proof = api["additive_proof"]
verifier = runpy.run_path(str(here / "verify-orbis-sdk.py"))
inventory = verifier["inventory"]
verify = verifier["verify"]


class ExportComparison(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.old = Path(tmp.name) / "old"
        self.new = Path(tmp.name) / "new"

    def make(self, root, entries, commit="same"):
        root.mkdir()
        for name, (payload, mode) in entries.items():
            path = root / name
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(payload)
            path.chmod(mode)
        (root / "sdk-manifest.json").write_text(json.dumps({
            "schema_version": 2, "name": "PS4 Kit", "headers_lock_sha256": "a" * 64,
            "kit_commit": commit, "files": inventory(root)}))

    def test_rejects_retired_layout_even_without_pin(self):
        self.make(self.old, {})
        manifest = self.old / "sdk-manifest.json"
        data = json.loads(manifest.read_text())
        for key, value in (("schema_version", 1), ("name", "other"), ("headers_lock_sha256", ""),
                           ("profile", "old"), ("stat_abi", "old"), ("stat72_lock_sha256", "old")):
            manifest.write_text(json.dumps({**data, key: value}))
            with self.subTest(key=key), self.assertRaises(ValueError):
                verify(self.old)

    def test_capability_contract(self):
        self.make(self.old, {})
        self.assertNotIn("capabilities", verify(self.old))
        files = [verifier["CAPABILITY_HEADER"], "include/ps4-kit/videodec2.h",
                 "include/orbis/AudioOut.h", "include/orbis/Net.h",
                 "lib/libSceVideodec2.so", "lib/libSceNet.so", "lib/libSceAudioOut.so"]
        self.make(self.new, {name: (b"example", 0o644) for name in files})
        manifest = self.new / "sdk-manifest.json"
        data = json.loads(manifest.read_text())
        with self.assertRaises(ValueError):
            verify(self.new)
        data["capabilities"] = verifier["capabilities"](data["files"])
        manifest.write_text(json.dumps(data))
        verify(self.new)
        data["capabilities"]["features"]["network"]["runtime"] = "available"
        manifest.write_text(json.dumps(data))
        with self.assertRaises(ValueError):
            verify(self.new)
        with self.assertRaises(ValueError):
            verifier["capabilities"](files[:-1])

    def test_equal_export(self):
        for root in (self.old, self.new):
            self.make(root, {"lib/a.a": (b"equal", 0o644)})
        result = compare(self.old, self.new)
        self.assertEqual(result["reference_manifest_sha256"], result["candidate_manifest_sha256"])
        self.assertEqual(result["unchanged_files"], 1)
        for key in ("added", "removed", "changed", "metadata_changed"):
            self.assertFalse(result[key])

    def test_content_executable_and_metadata(self):
        self.make(self.old, {"lib/a.a": (b"first", 0o644), "bin/cc": (b"tool", 0o644),
                             "include/rem.h": (b"same", 0o644)}, "a")
        self.make(self.new, {"lib/a.a": (b"second", 0o644), "bin/cc": (b"tool", 0o755),
                             "include/add.h": (b"same", 0o644)}, "b")
        result = compare(self.old, self.new)
        self.assertEqual(result["added"], ["include/add.h"])
        self.assertEqual(result["removed"], ["include/rem.h"])
        self.assertEqual(result["changed"], {"bin/cc": ["executable"], "lib/a.a": ["sha256"]})
        self.assertEqual(result["metadata_changed"], ["kit_commit"])

    def test_absence_is_not_null_metadata(self):
        for root in (self.old, self.new):
            self.make(root, {})
        manifest = self.new / "sdk-manifest.json"
        data = json.loads(manifest.read_text())
        data["optional"] = None
        manifest.write_text(json.dumps(data))
        self.assertEqual(compare(self.old, self.new)["metadata_changed"], ["optional"])

    def test_expected_pins_and_bad_inventory(self):
        commit = "b" * 40
        self.make(self.old, {"include/a.h": (b"decl", 0o644)}, commit)
        manifest = self.old / "sdk-manifest.json"
        sha = hashlib.sha256(manifest.read_bytes()).hexdigest()
        self.assertEqual(verify(self.old, expect_manifest_sha256=sha, expect_kit_commit=commit)["kit_commit"], commit)
        for option, msg in (
            (dict(expect_manifest_sha256="0" * 64), "Unexpected SDK manifest"),
            (dict(expect_kit_commit="a" * 40), "Unexpected kit commit"),
            (dict(expect_kit_commit="abcd"), "Invalid expected kit commit"),
        ):
            with self.subTest(option=option), self.assertRaisesRegex(ValueError, msg):
                verify(self.old, **option)
        (self.old / "include/a.h").write_bytes(b"tampered")
        with self.assertRaisesRegex(ValueError, "inventory"):
            verify(self.old, expect_manifest_sha256=sha, expect_kit_commit=commit)

    def test_additive_proof_cli_verified_inventories(self):
        entries={"lib/a.a":(b"same",0o644)}
        self.make(self.old,entries,"a"*40)
        self.make(self.new,{**entries,"include/ps4-kit/new.hpp":(b"header",0o644)},"b"*40)
        for root in (self.old,self.new):
            path=root/"sdk-manifest.json"
            path.write_text(json.dumps(json.loads(path.read_text()),indent=2)+"\n")
        proof=additive_proof(self.old,self.new)
        self.assertEqual(proof["added"],{"include/ps4-kit/new.hpp":{
            "sha256":hashlib.sha256(b"header").hexdigest(),"executable":False}})
        result=subprocess.run([str(here.parent/"ps4-kit"),"diff",str(self.old),str(self.new),"--additive-proof"],
                              capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual(json.loads(result.stdout),proof)
        (self.new/"include/ps4-kit/new.hpp").write_bytes(b"tampered")
        with self.assertRaisesRegex(ValueError,"inventory"):
            additive_proof(self.old,self.new)
        result=subprocess.run([str(here.parent/"ps4-kit"),"diff",str(self.old),str(self.new),"--additive-proof"],
                              capture_output=True,text=True)
        self.assertNotEqual(result.returncode,0)
        self.assertEqual(result.stdout,"")

    def test_provider_catalogue_cli_composes_and_does_not_write(self):
        base={"lib/a.a":(b"same",0o644)}
        first={**base,"include/ps4-kit/first.h":(b"first",0o644)}
        second={**first,"include/ps4-kit/second.h":(b"second",0o644)}
        self.make(self.old,base,"a"*40)
        self.make(self.new,first,"b"*40)
        third=self.new.with_name("third")
        self.make(third,second,"c"*40)
        for root in (self.old,self.new,third):
            path=root/"sdk-manifest.json"
            path.write_text(json.dumps(json.loads(path.read_text()),indent=2)+"\n")
        proof=additive_proof(self.old,self.new)
        catalogue=self.old.with_name("provider-catalogue.json")
        raw=json.dumps({"schema_version":1,"rules":[{k:v for k,v in proof.items() if k!="candidate"}]}).encode()
        catalogue.write_bytes(raw)
        command=[str(here.parent/"ps4-kit"),"diff",str(self.new),str(third),"--provider-additions",str(catalogue)]
        result=subprocess.run(command,capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)
        output=json.loads(result.stdout)
        self.assertEqual(len(output["rules"]),2)
        self.assertEqual(set(output["rules"][1]["added"]),set(second)-set(base))
        self.assertEqual(catalogue.read_bytes(),raw)
        # Rejouer chaque contrat avec le vrai vérificateur de cet export.
        additive=runpy.run_path(str(here/"verify-sdk-additive.py"))
        generated=catalogue.with_name("next.json")
        generated.write_text(result.stdout)
        for rule in output["rules"]:
            additive["verify_provider_addition"](third,rule["reference"]["manifest_sha256"],verify,generated)
        (third/"include/ps4-kit/second.h").write_text("different")
        refused=subprocess.run(command,capture_output=True,text=True)
        self.assertNotEqual(refused.returncode,0)
        self.assertEqual(refused.stdout,"")
        self.assertEqual(catalogue.read_bytes(),raw)

    def test_additive_proof_refuses_redirected_root(self):
        self.make(self.old,{},"a"*40)
        self.make(self.new,{},"b"*40)
        alias=self.old.with_name("alias");alias.symlink_to(self.old,target_is_directory=True)
        with self.assertRaisesRegex(ValueError,"redirigée"):
            additive_proof(alias,self.new)

    def test_refuses_inventory_tampering(self):
        for root in (self.old, self.new):
            self.make(root, {"include/a.h": (b"decl", 0o644)})
        (self.new / "include/a.h").write_bytes(b"modified")
        with self.assertRaisesRegex(ValueError, "inventory"):
            compare(self.old, self.new)


if __name__ == "__main__":
    unittest.main()
