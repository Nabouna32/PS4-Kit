#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Unit tests for the verified, isolated source preparation."""
import importlib.util
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_runtime", HERE / "prepare-kodi-runtime.py")
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)
spec = importlib.util.spec_from_file_location("patch_runtime", HERE / "patch-kodi-llvm22.py")
patcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patcher)


class PreparationTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def archive(self, names):
        archive = self.root / "sample.tar.gz"
        with tarfile.open(archive, "w:gz") as tar:
            for name, data in names:
                member = tarfile.TarInfo(name)
                member.size = len(data)
                tar.addfile(member, io.BytesIO(data))
        return archive

    def test_extract_only_regular_headers(self):
        archive = self.archive([
            ("OpenOrbis/PS4Toolchain/include/sys/example.h", b"header"),
            ("OpenOrbis/PS4Toolchain/bin/program", b"ignored")])
        base = self.root / "base"
        self.assertEqual(prepare.extract_headers(archive, base), 1)
        self.assertEqual((base / "include/sys/example.h").read_bytes(), b"header")
        self.assertFalse((base / "bin").exists())

    def test_reject_traversal(self):
        archive = self.archive([("OpenOrbis/PS4Toolchain/include/../escape", b"bad")])
        with self.assertRaisesRegex(ValueError, "Unsafe"):
            prepare.extract_headers(archive, self.root / "base")

    def test_reject_duplicate_header(self):
        name = "OpenOrbis/PS4Toolchain/include/one.h"
        archive = self.archive([(name, b"one"), (name, b"two")])
        with self.assertRaises(FileExistsError):
            prepare.extract_headers(archive, self.root / "base")

    def test_bad_archive_precedes_output_creation(self):
        archive = self.archive([("dummy", b"test")])
        output = self.root / "output"
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            prepare.prepare(archive, archive, output)
        self.assertFalse(output.exists())

    def test_prepared_tree_mutation_detected(self):
        workspace = self.root / "prepared"
        source = prepare.source_root(workspace, prepare.lock_fields())
        source.mkdir(parents=True)
        (workspace / "base").mkdir()
        path = source / "file"
        path.write_text("before")
        (workspace / "prepared.json").write_text(json.dumps(
            prepare.manifest(workspace, prepare.lock_fields())))
        prepare.verify(workspace)
        path.write_text("after")
        with self.assertRaisesRegex(ValueError, "identity changed"):
            prepare.verify(workspace)

    def test_exact_patch_rejects_missing_or_duplicate_rule(self):
        path = self.root / "source"
        path.write_text("one")
        patcher.replace_once(path, "one", "two")
        self.assertEqual(path.read_text(), "two")
        with self.assertRaises(ValueError):
            patcher.replace_once(path, "one", "two")
        path.write_text("one one")
        with self.assertRaises(ValueError):
            patcher.replace_once(path, "one", "two")


if __name__ == "__main__":
    unittest.main()
