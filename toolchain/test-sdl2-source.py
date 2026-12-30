#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("fetch-sdl2-source.py")))


def record(data):
    return {"bytes": len(data), "blob": hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()}


class Sdl2SourceTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.destination = self.root/"sources"
        self.data = {name: b"original text fixture" for name in API["TOP"]}
        self.data["src/example.c"] = b"int example(void) { return 0; }\n"
        self.lock = {"schema_version": 1, "repository": API["REPOSITORY"],
                     "commit": "a"*40, "files": {name: record(data) for name,data in self.data.items()}}
        self.calls = []

    def fixture(self, name, entry, commit):
        self.assertEqual(commit, "a"*40)
        self.calls.append(name)
        return self.data[name]

    def test_exact_acquisition_and_cache(self):
        acquire = API["acquire"]
        with self.assertRaisesRegex(ValueError, "absentes"):
            acquire(self.destination, self.lock)
        self.assertFalse(self.destination.exists())
        identity = acquire(self.destination, self.lock, download=True, downloader=self.fixture)
        self.assertEqual(sorted(self.calls), sorted(self.data))
        self.assertEqual(API["verify"](self.destination, dict(self.lock, source_inventory_sha256=identity)), identity)
        self.assertEqual(acquire(self.destination, self.lock, download=True, downloader=self.fixture), identity)
        self.assertEqual(len(self.calls), len(self.data))
        self.assertEqual(set(self.root.iterdir()), {self.destination})

    def test_extend_exact_subset_without_replacing_files(self):
        API["acquire"](self.destination, self.lock, download=True, downloader=self.fixture)
        existing = self.destination/"src/example.c"
        old = existing.stat()
        additional = "src/core/example.h"
        self.data[additional] = b"declaration"
        extended = dict(self.lock, files=dict(self.lock["files"], **{additional: record(self.data[additional])}))
        self.calls.clear()
        with self.assertRaisesRegex(ValueError, "incomplètes"):
            API["acquire"](self.destination, extended)
        API["acquire"](self.destination, extended, download=True, downloader=self.fixture)
        self.assertEqual(self.calls, [additional])
        self.assertEqual(existing.stat().st_ino, old.st_ino)
        self.assertEqual(existing.stat().st_mtime_ns, old.st_mtime_ns)
        self.assertEqual((self.destination/additional).read_bytes(), self.data[additional])
        self.assertEqual(set(self.root.iterdir()), {self.destination})

    def test_excludes_media_and_other_paths(self):
        for name in ("test/sample.wav", "src/sample.wav", "Xcode-iOS/drums/a.wav",
                     "include/SDL_test.h", "src/test/example.c", "../outside.c", "/src/example.c"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "interdite"):
                API["validate"](dict(self.lock, files=dict(self.lock["files"], **{name: record(b"fixture")})))
        lock = json.loads(API["LOCK"].read_text())
        self.assertTrue(all(API["allowed_source"](name) for name in lock["files"]))

    def test_bad_blob_no_publication(self):
        def wrong(name, entry, commit):
            return b"wrong"
        with self.assertRaisesRegex(ValueError, "Blob Git"):
            API["acquire"](self.destination, self.lock, download=True, downloader=wrong)
        self.assertEqual(list(self.root.iterdir()), [])

    def test_changed_extra_and_redirect_refused(self):
        API["acquire"](self.destination, self.lock, download=True, downloader=self.fixture)
        file = self.destination/"src/example.c"
        file.write_bytes(b"modified")
        with self.assertRaisesRegex(ValueError, "Taille source"):
            API["verify"](self.destination, self.lock)
        file.write_bytes(self.data["src/example.c"])
        extra = self.destination/"extra"
        extra.write_text("extra")
        with self.assertRaisesRegex(ValueError, "Inventaire exact"):
            API["verify"](self.destination, self.lock)
        extra.unlink()
        extra.symlink_to(file)
        with self.assertRaisesRegex(ValueError, "non régulière"):
            API["verify"](self.destination, self.lock)


if __name__ == "__main__":
    unittest.main()
