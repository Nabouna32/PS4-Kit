#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import runpy
from pathlib import Path
import unittest

API = runpy.run_path(str(Path(__file__).with_name("sdl2-notices.py")))


class NoticesTests(unittest.TestCase):
    def test_keep_complete_notice_and_deduplicate(self):
        block = b"/* Copyright A\nPermission to redistribute.\n*/"
        short = b"// Copyright B\n// BSD license\n"
        files = {"a.c": block+b"\nvoid f();\n", "b.h": block,
                 "c.c": short+b"int x;\n", "ignore.txt": b"/* Copyright C */"}
        found = API["collect"](files)
        self.assertEqual(found[block], {"a.c", "b.h"})
        self.assertEqual(found[short], {"c.c"})
        self.assertEqual(len(found), 2)

    def test_midfile_and_spdx(self):
        source = b"/* ordinary comment */\nint x;\n/* SPDX-License-Identifier: MIT */\n"
        found = API["collect"]({"a.c": source})
        self.assertEqual(list(found), [b"/* SPDX-License-Identifier: MIT */"])


if __name__ == "__main__":
    unittest.main()
