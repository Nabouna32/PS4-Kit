#!/usr/bin/env python3
"""Tests sur deux fichiers synthétiques, sans archive ni PRX tiers."""
import hashlib
import io
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("stage-app-runtime.py")))


class RuntimeTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.stage = self.root / "stage"
        self.stage.mkdir()
        self.archive = self.root / "test.tar"
        self.lock = {"members": {}}
        with tarfile.open(self.archive, "w") as archive:
            for name in ("libc.prx", "libSceFios2.prx"):
                data = ("test-" + name).encode()
                path = "fixture/" + name
                info = tarfile.TarInfo(path)
                info.size = len(data)
                archive.addfile(info, io.BytesIO(data))
                self.lock["members"][name] = {
                    "archive_path": path, "sha256": hashlib.sha256(data).hexdigest(),
                    "bytes": len(data)}
        self.lock["archive_sha256"] = API["digest"](self.archive)

    def test_missing_and_complete(self):
        with self.assertRaises(ValueError):
            API["check"](self.stage, self.lock)
        expected = API["install"](self.stage, self.archive, self.lock)
        self.assertEqual(API["check"](self.stage, self.lock), expected)
        self.assertEqual(API["install"](self.stage, self.archive, self.lock), expected)
        (self.stage / "sce_module/libSceFios2.prx").unlink()
        with self.assertRaisesRegex(ValueError, "libSceFios2"):
            API["check"](self.stage, self.lock)

    def test_hash_and_no_overwrite(self):
        self.lock["archive_sha256"] = "0"*64
        with self.assertRaisesRegex(ValueError, "Archive"):
            API["install"](self.stage, self.archive, self.lock)
        self.lock["archive_sha256"] = API["digest"](self.archive)
        (self.stage / "sce_module").mkdir()
        file = self.stage / "sce_module/libc.prx"
        file.write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "écraser"):
            API["install"](self.stage, self.archive, self.lock)
        self.assertEqual(file.read_bytes(), b"other")
        self.assertFalse((self.stage / "sce_module/libSceFios2.prx").exists())

    def test_symlink(self):
        (self.stage / "sce_module").symlink_to(self.root, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, "sce_module"):
            API["install"](self.stage, self.archive, self.lock)


if __name__ == "__main__":
    unittest.main()
