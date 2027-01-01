#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API=runpy.run_path(str(Path(__file__).with_name("fetch-medialibrary-source.py")))


def record(data):
    return {"size":len(data),"sha256":hashlib.sha256(data).hexdigest(),
            "git_blob":hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()}


class SourceTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.directory=Path(tmp.name).resolve()/"source"
        self.data={}
        self.lock={}
        for repo,(commit,prefix,top) in API["REPOS"].items():
            files={}
            for name in sorted(top|({"src/fixture.cpp"} if repo=="medialibrary" else {"vlcpp/fixture.hpp"})):
                data=(repo+"/"+name+"\n").encode()
                self.data[(repo,name)]=data
                files[name]=record(data)
            self.lock[repo]={"commit":commit,"files":files,"parts":{}}

    def download(self,entry):
        return self.data[(entry[0],entry[2])]

    def test_acquire_and_reuse(self):
        with self.assertRaisesRegex(ValueError,"incomplètes"):
            API["acquire"](self.directory,self.lock)
        identity=API["acquire"](self.directory,self.lock,download=True,downloader=self.download)
        self.assertEqual(API["acquire"](self.directory,self.lock),identity)
        self.assertEqual(API["acquire"](self.directory,self.lock,download=True,
            downloader=lambda _:self.fail("téléchargement inutile")),identity)
        (self.directory/"src/fixture.cpp").unlink()
        calls=[]
        def retrieve(entry):
            calls.append(entry[2])
            return self.download(entry)
        self.assertEqual(API["acquire"](self.directory,self.lock,download=True,downloader=retrieve),identity)
        self.assertEqual(calls,["src/fixture.cpp"])
        (self.directory/"source-inventory.json").write_text(json.dumps(self.lock))
        self.assertEqual(API["acquire"](self.directory,self.lock),identity)
        (self.directory/"source-inventory.json").write_text("{}")
        with self.assertRaisesRegex(ValueError,"Inventaire local"):
            API["acquire"](self.directory,self.lock)

    def test_untrusted_files_and_blobs(self):
        for name in ("ci/dummy.mp3","src/music.mp3","test/samples/a.cpp","src/../../evil.cpp"):
            self.lock["medialibrary"]["files"][name]=record(b"non-media fixture\n")
            with self.assertRaises(ValueError):
                API["inventory"](self.lock)
            del self.lock["medialibrary"]["files"][name]
        with self.assertRaisesRegex(ValueError,"Blob"):
            API["acquire"](self.directory,self.lock,download=True,downloader=lambda _:b"invalid")
        self.assertFalse(self.directory.exists())
        API["acquire"](self.directory,self.lock,download=True,downloader=self.download)
        (self.directory/"src/fixture.cpp").write_text("wrong")
        with self.assertRaisesRegex(ValueError,"Taille"):
            API["acquire"](self.directory,self.lock,download=True,downloader=self.download)


if __name__=="__main__":
    unittest.main()
