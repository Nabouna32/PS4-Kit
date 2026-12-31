#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
import hashlib
import runpy
import subprocess
import tempfile
import unittest
from unittest.mock import patch

HERE=Path(__file__).resolve().parent
CACHE=runpy.run_path(str(HERE/"port-cache.py"))
EXCHANGE=runpy.run_path(str(HERE.parent/"scripts/promote-sdk.py"))["exchange"]


class CacheTests(unittest.TestCase):
    def test_build_reuse_invalidation_and_failure(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp).resolve()
            output=root/"candidate"
            calls=[]
            value=[1]
            def build(path):
                calls.append(value[0])
                path.mkdir()
                source=path/"test.c"
                source.write_text(f"int value(void) {{ return {value[0]}; }}\n")
                subprocess.run(["cc", "-c", str(source), "-o", str(path/"test.o")], check=True)
                source.unlink()
            def inventory(path):
                return {"test.o": hashlib.sha256((path/"test.o").read_bytes()).hexdigest()}
            refresh=lambda inputs, builder=build: CACHE["refresh"](output, inputs, builder, inventory, EXCHANGE)
            self.assertEqual(refresh({"input":1}), "REBUILT")
            original=inventory(output)
            self.assertEqual(refresh({"input":1}), "REUSED")
            self.assertEqual(calls, [1])
            value[0]=2
            self.assertEqual(refresh({"input":2}), "REBUILT")
            current=inventory(output)
            self.assertNotEqual(original,current)
            self.assertEqual(calls,[1,2])
            def fail(path):
                path.mkdir()
                raise RuntimeError("compile failed")
            with self.assertRaises(RuntimeError): refresh({"input":3},fail)
            self.assertEqual(inventory(output),current)
            self.assertEqual(refresh({"input":2}), "REUSED")
            value[0]=4
            with patch.object(Path, "replace", side_effect=OSError("receipt unavailable")):
                with self.assertRaises(OSError): refresh({"input":4})
            self.assertEqual(inventory(output),current)
            self.assertEqual(refresh({"input":2}), "REUSED")
            output.rename(root/"active")
            self.assertEqual(refresh({"input":2}), "REUSED_ACTIVE")
            value[0]=3
            self.assertEqual(refresh({"input":3}), "REBUILT")
            self.assertEqual(inventory(root/"active"),current)
            self.assertEqual(calls,[1,2,4,3])
            (output/"test.o").write_bytes(b"corrupt")
            with self.assertRaisesRegex(ValueError,"modifié"): refresh({"input":4})
            self.assertEqual((output/"test.o").read_bytes(),b"corrupt")
    def test_unmanaged_candidate_preserved(self):
        with tempfile.TemporaryDirectory() as temp:
            output=Path(temp).resolve()/"candidate"
            output.mkdir();(output/"keep").write_text("untouched")
            with self.assertRaisesRegex(ValueError,"non géré"):
                CACHE["refresh"](output,{},lambda p:self.fail("unexpected build"),lambda p:{},EXCHANGE)
            self.assertEqual((output/"keep").read_text(),"untouched")

if __name__ == "__main__": unittest.main()
