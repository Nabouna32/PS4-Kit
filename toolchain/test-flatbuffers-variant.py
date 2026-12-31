#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import os
from pathlib import Path
import subprocess
import unittest

TOOLCHAIN=Path(__file__).resolve().parent


class Variant(unittest.TestCase):
    def resolve(self,variant):
        env={**os.environ,"TOOLCHAIN":str(TOOLCHAIN)}
        env.pop("PS4_KIT_FLATBUFFERS_VARIANT",None)
        if variant is not None:
            env["PS4_KIT_FLATBUFFERS_VARIANT"]=variant
        return subprocess.run(["bash","-eu","-c",
            'toolchain="$TOOLCHAIN"; source "$toolchain/flatbuffers-variant.sh"; printf "%s\n" "$version" "$source_directory" "$sha"'],
            env=env,capture_output=True,text=True)

    def test_default_and_piers(self):
        default=self.resolve(None)
        self.assertEqual(default.returncode,0,default.stderr)
        self.assertEqual(default.stdout.splitlines()[0],"26.12.11")
        piers=self.resolve("piers")
        self.assertEqual(piers.returncode,0,piers.stderr)
        self.assertEqual(piers.stdout.splitlines(),["23.3.3","flatbuffers-23.3.3",
            "8aff985da30aaab37edf8e5b02fda33ed4cbdd962699a8e2af98fdef306f4e4d"])
        self.assertNotEqual(default.stdout,piers.stdout)

    def test_refuse_unknown_variant(self):
        result=self.resolve("23")
        self.assertNotEqual(result.returncode,0)
        self.assertIn("inconnue",result.stderr)


if __name__=="__main__":
    unittest.main()
