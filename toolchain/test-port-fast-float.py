#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import io
import json
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("install-port.py")))


class FastFloatPortTests(unittest.TestCase):
    def test_metadata(self):
        lock = json.loads(API["FAST_FLOAT_LOCK"].read_text())
        self.assertEqual(lock["version"], "9.0.2")
        self.assertEqual(sum(name.startswith("include/") for name in lock["files"]), 9)
        self.assertTrue({"LICENSE-MIT", "LICENSE-APACHE", "LICENSE-BOOST", "AUTHORS",
                         "CONTRIBUTORS"} <= lock["files"].keys())
        files = API["header_metadata"]({Path("include/fast_float/example.h"): b"fixture"},
                         lock, "fast-float", "fast_float", "FastFloat::fast_float", "Numbers",
                         API["FAST_FLOAT_LOCK"], cxx="cxx_std_11", cmake_name="FastFloat")
        self.assertIn(b"FastFloat::fast_float", files[Path("FastFloatConfig.cmake")])
        self.assertIn(b"cxx_std_11", files[Path("FastFloatConfig.cmake")])
        self.assertIn(b"Libs:\n", files[Path("lib/pkgconfig/fast-float.pc")])
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            API["install"](files, root/"common")
            promote = runpy.run_path(str(API["FAST_FLOAT_LOCK"].parents[1]/"scripts/promote-provider.py"))
            manifest = "common/share/fast-float-artifacts.sha256"
            specs = {manifest: promote["digest"](root/manifest)}
            self.assertEqual(promote["verify"](root, specs), len(files))


    def test_locked_tar(self):
        name = "include/example.h"
        content = b"fixture"
        blob = hashlib.sha1(f"blob {len(content)}\0".encode()+content).hexdigest()
        with tempfile.TemporaryDirectory() as work:
            package = Path(work).resolve()/"source.tar.gz"
            def fixture(duplicate=False, payload=content):
                with tarfile.open(package, "w:gz") as archive:
                    for _ in range(2 if duplicate else 1):
                        info = tarfile.TarInfo("root/"+name)
                        info.size = len(payload)
                        archive.addfile(info, io.BytesIO(payload))
                return {"sha256": hashlib.sha256(package.read_bytes()).hexdigest(),
                        "url": "fixture",
                        "files": {name: {"sha256": hashlib.sha256(content).hexdigest(), "blob": blob}}}
            dest = {name: Path(name)}
            lock = fixture()
            self.assertEqual(API["locked_tar_files"](package, lock, "root", dest), {Path(name):content})
            with self.assertRaisesRegex(ValueError, "incomplet"):
                API["locked_tar_files"](package, lock, "root", {})
            lock = fixture(duplicate=True)
            with self.assertRaisesRegex(ValueError, "ambigu"):
                API["locked_tar_files"](package, lock, "root", dest)
            lock = fixture(payload=b"modified")
            with self.assertRaisesRegex(ValueError, "Blob source"):
                API["locked_tar_files"](package, lock, "root", dest)

    def test_reject_bad_archive(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work).resolve()/"invalid.tar.gz"
            path.write_bytes(b"fixture")
            with self.assertRaisesRegex(ValueError, "Empreinte incorrecte"):
                API["fast_float"](path)


if __name__ == "__main__":
    unittest.main()
