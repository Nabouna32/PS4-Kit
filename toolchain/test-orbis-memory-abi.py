#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Regression tests for the exact libkernel capacity declarations."""
from pathlib import Path
import runpy
import unittest

api = runpy.run_path(str(Path(__file__).with_name("orbis-memory-abi.py")))
replace = api["replace_signatures"]
repair = api["repair_memory_declarations"]
pairs = api["REPLACEMENTS"]


class MemoryDeclaration(unittest.TestCase):
    def test_exact_replacements(self):
        source = b"prefix\n" + pairs[0][0] + b"\nunchanged\n" + pairs[1][0] + b"\n"
        expected = b"prefix\n" + pairs[0][1] + b"\nunchanged\n" + pairs[1][1] + b"\n"
        self.assertEqual(replace(source), expected)

    def test_missing_duplicate_or_already_corrected(self):
        for source in (pairs[0][0], pairs[1][0], pairs[0][0] * 2 + pairs[1][0],
                       pairs[0][1] + pairs[1][0], pairs[0][0] + pairs[1][1]):
            with self.subTest(source=source), self.assertRaises(ValueError):
                replace(source)

    def test_source_identity_required(self):
        with self.assertRaisesRegex(ValueError, "Unrecognized"):
            repair(pairs[0][0] + pairs[1][0])


if __name__ == "__main__":
    unittest.main()
