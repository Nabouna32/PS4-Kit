#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import io
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest

API=runpy.run_path(str(Path(__file__).with_name("prepare-ttf.py")))


class TTFTests(unittest.TestCase):
    def test_exact_subset_and_tamper(self):
        with tempfile.TemporaryDirectory() as temp:
            path=Path(temp)/"sources.tar"
            sources={"SDL_ttf.c":b"code", "SDL_ttf.h":b"header", "LICENSE.txt":b"license"}
            with tarfile.open(path,"w") as archive:
                for name,data in dict(sources, unrelated=b"ignored").items():
                    member=tarfile.TarInfo("SDL2_ttf-2.24.0/"+name)
                    member.size=len(data)
                    archive.addfile(member,io.BytesIO(data))
            lock={"version":"2.24.0","archive_sha256":hashlib.sha256(path.read_bytes()).hexdigest(),
                  "files":{name:{"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest(),
                            "blob":hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()}
                           for name,data in sources.items()}}
            self.assertEqual(API["read_sources"](path,lock),{Path(name):data for name,data in sources.items()})
            lock["files"]["SDL_ttf.c"]["blob"]="0"*40
            with self.assertRaises(ValueError):
                API["read_sources"](path,lock)
            lock["archive_sha256"]="0"*64
            with self.assertRaises(ValueError):
                API["read_sources"](path,lock)


if __name__=="__main__":
    unittest.main()
