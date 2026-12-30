#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("install-port.py")))


class EarcutPortTests(unittest.TestCase):
    def test_metadata_and_immutable_cache(self):
        lock = json.loads(API["EARCUT_LOCK"].read_text())
        self.assertEqual(lock["version"], "3.2.5")
        files = API["header_metadata"]({
            Path("include/mapbox/earcut.hpp"): b"fixture",
            Path("licenses/earcut/LICENSE"): b"fixture notice",
        }, lock,"earcut","Earcut","earcut::earcut","Polygon triangulation headers",
           API["EARCUT_LOCK"],cxx="cxx_std_17")
        manifest = Path("share/earcut-artifacts.sha256")
        self.assertEqual(files[manifest].decode().splitlines(), [
            f"{hashlib.sha256(data).hexdigest()}  ./{path.as_posix()}"
            for path,data in sorted(files.items(),key=lambda item:item[0].as_posix()) if path!=manifest])
        with tempfile.TemporaryDirectory() as work:
            package=Path(work).resolve()/"common"
            self.assertEqual(API["install"](files,package),"Installation terminée")
            self.assertEqual(API["install"](files,package),"Cache vérifié")
            self.assertIn(b"cxx_std_17",(package/"earcutConfig.cmake").read_bytes())
            with (package/"include/mapbox/earcut.hpp").open("ab") as f:f.write(b"altered")
            with self.assertRaises(ValueError):API["install"](files,package)

    def test_reject_bad_archive(self):
        with tempfile.TemporaryDirectory() as work:
            path=Path(work).resolve()/"bad.tar.gz"
            path.write_bytes(b"not the source")
            with self.assertRaisesRegex(ValueError,"Empreinte incorrecte"):
                API["earcut"](path)
            alias=path.with_name("alias.tar.gz");alias.symlink_to(path)
            with self.assertRaisesRegex(ValueError,"non redirigée"):
                API["earcut"](alias)


if __name__=="__main__":
    unittest.main()
