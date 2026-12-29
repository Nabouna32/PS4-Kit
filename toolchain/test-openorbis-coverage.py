#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contrôler les régressions de couverture sans SDK ni console."""
import csv
import hashlib
import io
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest

api = runpy.run_path(str(Path(__file__).with_name("inventory-openorbis.py")))
check = api["check_coverage"]
compare = api["compare"]


class Coverage(unittest.TestCase):
    def test_reference(self):
        with api["REFERENCE"].open(encoding="utf-8", newline="") as stream:
            rows = [tuple(row) for row in csv.reader(stream, delimiter="\t")][1:]
        check(rows)
        for state, path, _ in rows:
            if state in ("hors export", "hors runtime LLVM du Kit", "annexe stb"):
                self.assertEqual(api["excluded_state"](path), state, path)
        stubs = [row for row in rows if row[1].startswith("lib/") and row[1].endswith(".so")]
        self.assertEqual(len(stubs), 422)
        self.assertTrue(all(state == "identique" and path == target for state, path, target in stubs))
        with self.assertRaisesRegex(ValueError, "libSceUsbStorageAux"):
            check([row for row in rows if row[1] != "lib/libSceUsbStorageAux.so"])
        with self.assertRaisesRegex(ValueError, "SDL.h"):
            check([("différent", path, target) if path == "include/SDL2/SDL.h"
                   else (state, path, target) for state, path, target in rows])

    def test_archive(self):
        with tempfile.TemporaryDirectory() as folder:
            archive = Path(folder) / "sample.tar.gz"
            path = "lib/sample.so"
            with tarfile.open(archive, "w:gz") as out:
                info = tarfile.TarInfo("OpenOrbis/PS4Toolchain/" + path)
                info.size = 3
                out.addfile(info, io.BytesIO(b"abc"))
            record = {"openorbis_sha256": hashlib.sha256(archive.read_bytes()).hexdigest(),
                      "files": {path: {"sha256": hashlib.sha256(b"abc").hexdigest()}}}
            self.assertEqual(compare(archive, record), [("identique", path, path)])
            record["files"][path]["sha256"] = "0" * 64
            self.assertEqual(compare(archive, record), [("différent", path, path)])
            record["files"].clear()
            with self.assertRaisesRegex(ValueError, "Famille OpenOrbis non qualifiée"):
                compare(archive, record)
            self.assertEqual(api["excluded_state"]("samples/example.c"), "hors export")
            self.assertEqual(api["excluded_state"]("include/c++/v1/old"), "hors runtime LLVM du Kit")
            self.assertEqual(api["excluded_state"]("include/stb/tests/test.c"), "annexe stb")
            with self.assertRaisesRegex(ValueError, "non qualifiée"):
                api["excluded_state"]("lib/new.a")
            record["openorbis_sha256"] = "0" * 64
            with self.assertRaisesRegex(ValueError, "Archive différente"):
                compare(archive, record)


if __name__ == "__main__":
    unittest.main()
