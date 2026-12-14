#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests of the strict ELF link evidence gates."""
import importlib.util
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

spec = importlib.util.spec_from_file_location(
    "qualify_link", Path(__file__).with_name("qualify-kodi-link.py"))
link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(link)


class LinkTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def archive(self, entries):
        path = self.root / "sample.tar.gz"
        with tarfile.open(path, "w:gz") as archive:
            for name, kind, data in entries:
                member = tarfile.TarInfo(link.PREFIX + name)
                member.type = kind
                if kind == tarfile.REGTYPE:
                    member.size = len(data)
                    archive.addfile(member, io.BytesIO(data))
                else:
                    member.linkname = "outside"
                    archive.addfile(member)
        return path

    def valid_entries(self):
        return [(name, tarfile.REGTYPE, name.encode()) for name in link.INPUTS]

    def test_extract_only_allowed_inputs(self):
        archive = self.archive(self.valid_entries() +
                               [("lib/libc++.a", tarfile.REGTYPE, b"old ABI")])
        output = self.root / "out"
        actual = link.extract_inputs(archive, output, link.runtime.digest(archive))
        self.assertEqual(set(actual), set(link.INPUTS))
        self.assertFalse((output / "lib/libc++.a").exists())

    def test_bad_digest_rejected_before_output(self):
        archive = self.archive(self.valid_entries())
        output = self.root / "out"
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            link.extract_inputs(archive, output, "0" * 64)
        self.assertFalse(output.exists())

    def test_missing_duplicate_and_link_rejected(self):
        cases = [self.valid_entries()[1:],
                 self.valid_entries() + [self.valid_entries()[0]],
                 [(link.INPUTS[0], tarfile.SYMTYPE, b"")] + self.valid_entries()[1:]]
        for number, entries in enumerate(cases):
            with self.subTest(case=number):
                archive = self.archive(entries)
                with self.assertRaises(ValueError):
                    link.extract_inputs(archive, self.root / str(number),
                                        link.runtime.digest(archive))

    def test_needed_names_and_no_search_path(self):
        valid = "\n".join(f"(NEEDED) Shared library: [{n}]" for n in link.INTERFACES)
        self.assertEqual(link.dynamic_needed(valid), list(link.INTERFACES))
        for bad in (valid.replace("libkernel.so", "/host/libkernel.so"),
                    valid + "\n(RUNPATH) /host", valid + "\n(NEEDED) Shared library: [unexpected.so]"):
            with self.assertRaises(ValueError):
                link.dynamic_needed(bad)

    def test_strong_import_requires_provider(self):
        self.assertEqual(link.import_map({"one": "U", "weak": "w"}, {"lib": {"one"}}),
                         {"one": ["lib"], "weak": []})
        with self.assertRaisesRegex(ValueError, "Unresolved strong"):
            link.import_map({"missing": "U"}, {"lib": {"one"}})

    def test_symbol_format(self):
        self.assertEqual(link.symbols("one U 0 0\ntwo w 0 0\n"), {"one": "U", "two": "w"})
        with self.assertRaises(ValueError):
            link.symbols("invalid line")


if __name__ == "__main__":
    unittest.main()
