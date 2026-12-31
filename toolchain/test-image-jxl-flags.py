#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import runpy
from pathlib import Path
import tempfile
import unittest

API=runpy.run_path(str(Path(__file__).with_name("image-jxl-flags.py")))


class ImageJxlFlags(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name).resolve()
        self.roots={name:self.root/name for name in API["FAMILIES"]}
        for root in self.roots.values():
            (root/"include").mkdir(parents=True)
            (root/"lib").mkdir()
        for name,family in API["LIBRARIES"].items():
            (self.roots[family]/"lib"/("lib"+name+".a")).write_bytes(b"!<arch>\n")
        self.cflags=["-I"+str(root/"include") for root in self.roots.values()]+sorted(API["DEFINES"])
        self.libs=["-L"+str(root/"lib") for root in self.roots.values()]
        self.libs+=["-l"+name for name in API["LIBRARIES"]]+["-lc++","-lm"]

    def test_exact_static_archives_and_order(self):
        cflags,libs=API["absolute_flags"](self.cflags,self.libs,self.roots)
        self.assertEqual(cflags,self.cflags)
        self.assertEqual(libs,[str(self.roots[family]/"lib"/("lib"+name+".a"))
                               for name,family in API["LIBRARIES"].items()]+["-lc++","-lm"])
        self.assertFalse(any(flag.startswith("-L") for flag in libs))

    def test_refuse_foreign_missing_and_runtime(self):
        for extra in ("-lstdc++","-lunknown","-L"+str(self.root)):
            with self.subTest(extra=extra),self.assertRaises(ValueError):
                API["absolute_flags"](self.cflags,self.libs+[extra],self.roots)
        with self.assertRaises(ValueError):
            API["absolute_flags"](self.cflags+["-I"+str(self.root)],self.libs,self.roots)
        with self.assertRaises(ValueError):
            API["absolute_flags"](self.cflags+["-DUNATTESTED"],self.libs,self.roots)
        with self.assertRaises(ValueError):
            API["absolute_flags"](self.cflags,[x for x in self.libs if x!="-ljxl_cms"],self.roots)
        archive=self.roots["libjxl"]/"lib/libjxl.a"
        archive.unlink()
        archive.symlink_to(self.roots["libjxl"]/"lib/libjxl_cms.a")
        with self.assertRaises(ValueError):
            API["absolute_flags"](self.cflags,self.libs,self.roots)


if __name__=="__main__":
    unittest.main()
