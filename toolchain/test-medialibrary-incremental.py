#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest

API=runpy.run_path(str(Path(__file__).with_name("medialibrary_incremental.py")))
BUILD=runpy.run_path(str(Path(__file__).with_name("build-medialibrary.py")))


class IncrementalTest(unittest.TestCase):
    def test_real_ninja_header_change_same_timestamp(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            (root/"a.h").write_text("#define N 1\n")
            (root/"a.c").write_text('#include "a.h"\nint a(void) {return N;}\n')
            (root/"b.c").write_text("int b(void) {return 2;}\n")
            (root/"build.ninja").write_text(
                "rule cc\n  command = cc -nostdinc -MD -MF $out.d -c $in -o $out\n"
                "  depfile = $out.d\n  deps = gcc\n"
                "build a.o: cc a.c\nbuild b.o: cc b.c\ndefault a.o b.o\n")
            def ninja():
                return subprocess.check_output(["ninja","-C",str(root)],text=True)
            ninja()
            snapshot=API["snapshot"](root,[root],"fixture")
            self.assertEqual(set(snapshot["objects"]),{"a.o","b.o"})
            self.assertEqual(API["changed_objects"](root,snapshot,[root]),[])
            old_b=(root/"b.o").stat().st_mtime_ns
            old_a=API["digest"](root/"a.o")
            header=root/"a.h"
            old=header.stat()
            header.write_text("#define N 3\n")
            os.utime(header,ns=(old.st_atime_ns,old.st_mtime_ns))
            self.assertIn("no work to do",ninja())
            dirty=API["changed_objects"](root,snapshot,[root])
            self.assertEqual(dirty,["a.o"])
            self.assertEqual(API["invalidate"](root,dirty),1)
            out=ninja()
            self.assertIn("a.c",out)
            self.assertNotIn("b.c",out)
            self.assertNotEqual(API["digest"](root/"a.o"),old_a)
            self.assertEqual((root/"b.o").stat().st_mtime_ns,old_b)
            self.assertIn("no work to do",ninja())
            after=API["snapshot"](root,[root],"fixture")
            self.assertEqual(API["changed_objects"](root,after,[root]),[])
            obj=root/"a.o"
            st=obj.stat()
            with obj.open("ab") as stream:
                stream.write(b"controlled test corruption")
            os.utime(obj,ns=(st.st_atime_ns,st.st_mtime_ns))
            self.assertEqual(API["changed_objects"](root,after,[root]),["a.o"])
            API["invalidate"](root,["a.o"])
            self.assertIn("a.c",ninja())
            self.assertEqual(API["digest"](obj),after["object_files"]["a.o"])
            with self.assertRaises(ValueError):
                API["invalidate"](root,["../outside.o"])

    def test_new_header_only_rebuilds_conditional_object(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            (root/"a.c").write_text('#if __has_include("new.h")\n#include "new.h"\n#else\n#define N 1\n#endif\nint a(void) {return N;}\n')
            (root/"b.c").write_text("int b(void) {return 2;}\n")
            (root/"build.ninja").write_text(
                "rule cc\n  command = cc -nostdinc -MD -MF $out.d -c $in -o $out\n"
                "  depfile = $out.d\n  deps = gcc\n"
                "build a.o: cc a.c\nbuild b.o: cc b.c\ndefault a.o b.o\n")
            def ninja():
                return subprocess.check_output(["ninja","-C",str(root)],text=True)
            ninja()
            snapshot=API["snapshot"](root,[root],"fixture")
            new=root/"new.h"
            new.write_text("#define N 3\n")
            self.assertIn("no work to do",ninja())
            self.assertEqual(API["added_header_objects"](root,snapshot,[new],[root]),["a.o"])
            unrelated=root/"unused.h"
            unrelated.write_text("#define M 4\n")
            self.assertEqual(API["added_header_objects"](root,snapshot,[unrelated],[root]),[])
            API["invalidate"](root,["a.o"])
            out=ninja()
            self.assertIn("a.c",out)
            self.assertNotIn("b.c",out)

    def test_pending_build_does_not_authorize_link(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            archive=root/"fixture.a"
            archive.write_bytes(b"fixture")
            origin={"medialibrary_sha256":API["digest"](archive)}
            self.assertEqual(BUILD["configured_proof"](root,origin,archive),origin)
            (root/"incremental-pending.json").write_text("{}")
            with self.assertRaisesRegex(ValueError,"incomplète"):
                BUILD["configured_proof"](root,origin,archive)

    def test_removed_root_and_provider_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            old=root/"old"
            old.mkdir()
            path=old/"header.h"
            path.write_text("fixture")
            data={"files":{str(path):API["digest"](path)},"objects":{"a.o":[str(path)]}}
            self.assertEqual(API["changed_objects"](root,data,[root/"new"]),["a.o"])
            first={"family":"sqlite","profile":"debug","version":"1",
                   "manifest_sha256":"a"*64,"modules":["sqlite3"],"sdk_identity":"relink_required"}
            later={**first,"sdk_identity":"identical"}
            self.assertEqual(BUILD["provider_inputs"]([first]),BUILD["provider_inputs"]([later]))
            self.assertNotEqual(BUILD["provider_inputs"]([first]),
                                BUILD["provider_inputs"]([{**later,"manifest_sha256":"b"*64}]))


if __name__=="__main__":
    unittest.main()
