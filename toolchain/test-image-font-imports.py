#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import runpy
from pathlib import Path
import unittest

API=runpy.run_path(str(Path(__file__).with_name("audit-image-font-imports.py")))


class ImportAudit(unittest.TestCase):
    def test_declarations_ignore_comments_and_report_empty(self):
        text="""/* void sceHidden(); */
void sceA(); // void sceIgnored();
int sceB(
    const void* p, int flags
);
int sceC(void);
"""
        self.assertEqual(API["declarations"](text),{"sceA":True,"sceB":False,"sceC":False})
        with self.assertRaises(ValueError):
            API["declarations"]("void sceA(); void sceA();")

    def test_exports_and_difference(self):
        text="0000000000000000 T sceA\n0000000000000001 W sceB\n0000000000000010 D sceData\n0000000000000011 T cleanUpLibrary\n"
        self.assertEqual(API["exports"](text),{"sceA","sceB"})
        result=API["compare"]({"sceA":True,"sceC":False},{"sceA","sceB"})
        self.assertEqual(result["missing_declarations"],["sceB"])
        self.assertEqual(result["missing_exports"],["sceC"])
        self.assertEqual(result["empty_parameter_lists"],["sceA"])
        self.assertEqual(result["abi"],"NOT_VERIFIED")

    def test_witness_never_calls_native_symbols(self):
        text=API["source"]("orbis/Fixture.h",["sceA","sceB"])
        self.assertIn("__typeof__(&sceA) volatile ref_0 = &sceA;",text)
        self.assertIn("missing += ref_0 == 0;",text)
        self.assertNotIn("sceA(",text)
        self.assertNotIn("sceB(",text)


if __name__=="__main__":
    unittest.main()
