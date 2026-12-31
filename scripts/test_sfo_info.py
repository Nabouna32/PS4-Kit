#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests sur métadonnées synthétiques originales, jamais sur un PKG."""
import json
import os
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import tempfile
import unittest

SCRIPTS = Path(__file__).resolve().parent
API = runpy.run_path(str(SCRIPTS / "sfo_info.py"))
inspect = API["inspect_sfo"]


def fixture(fields):
    """Petit enregistrement PSF de laboratoire, sans métadonnées système."""
    keys, values, entries = bytearray(), bytearray(), bytearray()
    for name, fmt, value, capacity in fields:
        entries.extend(struct.pack("<HHIII", len(keys), fmt, len(value), capacity, len(values)))
        keys.extend(name.encode("ascii") + b"\0")
        values.extend(value + bytes(capacity-len(value)))
    key_start = 20 + len(entries)
    padding = (-key_start-len(keys)) % 4
    value_start = key_start + len(keys) + padding
    return bytes(struct.pack("<4sIIII", b"\x00PSF", 0x101, key_start, value_start, len(fields))
                 + entries + keys + bytes(padding) + values)


class SfoTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.data=fixture([
            ("TITLE",0x204,"Mire écran".encode("utf-8")+b"\0",32),
            ("VERSION",0x204,b"01.02\0",8),
            ("FIXTURE_COUNT",0x404,struct.pack("<I",17),4)])
        self.path=self.root/"fixture.sfo"
        self.path.write_bytes(self.data)

    def test_exact_metadata_unicode_and_integer(self):
        result=inspect(self.data)
        self.assertEqual(result["format_version"],"1.01")
        self.assertEqual(result["fields"]["TITLE"],{"type":"utf8","value":"Mire écran","capacity":32})
        self.assertEqual(result["fields"]["FIXTURE_COUNT"]["value"],17)
        self.assertEqual(API["read_plain"](self.path),result)
        self.assertEqual(self.path.read_bytes(),self.data)

    def test_reject_wrapped_or_unknown_format(self):
        for data in (b"SCEC"+bytes(2048)+self.data,b"PKG"+self.data,b"bad"):
            with self.subTest(prefix=data[:4]):
                with self.assertRaises(ValueError): inspect(data)
        bad=bytearray(self.data)
        struct.pack_into("<I",bad,4,0x102)
        with self.assertRaisesRegex(ValueError,"Version"):
            inspect(bad)

    def test_offsets_count_and_lengths(self):
        for offset,value in ((8,0),(12,1),(16,10000000),(24,10000000),
                             (28,1),(32,10000000)):
            with self.subTest(offset=offset):
                bad=bytearray(self.data)
                struct.pack_into("<I",bad,offset,value)
                with self.assertRaises(ValueError): inspect(bad)

    def test_duplicate_keys_and_overlapping_values(self):
        good=fixture([("A",0x204,b"a\0",4),("B",0x204,b"b\0",4)])
        bad=bytearray(good)
        struct.pack_into("<H",bad,36,0)
        with self.assertRaisesRegex(ValueError,"dupliqué"):
            inspect(bad)
        bad=bytearray(good)
        struct.pack_into("<I",bad,48,0)
        with self.assertRaisesRegex(ValueError,"chevauchants"):
            inspect(bad)

    def test_reject_unsupported_type_and_bad_utf8(self):
        for data in (fixture([("TAG",0x204,b"bad",8)]),
                     fixture([("TAG",0x204,b"a\0b\0",8)]),
                     fixture([("TAG",0x204,b"\xff\0",8)]),
                     fixture([("TAG",0x0004,b"special",12)])):
            with self.assertRaises(ValueError): inspect(data)

    def test_file_kind_and_size(self):
        link=self.root/"link.sfo"
        link.symlink_to(self.path)
        with self.assertRaises(OSError): API["read_plain"](link)
        fifo=self.root/"pipe"
        os.mkfifo(fifo)
        with self.assertRaises(ValueError): API["read_plain"](fifo)
        oversized=self.root/"oversized"
        with oversized.open("wb") as stream:
            stream.truncate(API["MAX_BYTES"]+1)
        with self.assertRaises(ValueError): API["read_plain"](oversized)

    def test_relocated_cli_readonly(self):
        bin_dir=self.root/"export/bin"
        bin_dir.mkdir(parents=True)
        executable=bin_dir/"ps4-kit-sfo-info"
        shutil.copyfile(SCRIPTS/"sfo_info.py",executable)
        executable.chmod(0o755)
        for command in ([str(executable),str(self.path)],
                        [str(SCRIPTS.parent/"ps4-kit"),"sfo-info",str(self.path)]):
            result=subprocess.run(command,capture_output=True,text=True,check=True)
            self.assertEqual(json.loads(result.stdout),inspect(self.data))
        result=subprocess.run([executable,self.path,"--write"],capture_output=True,text=True)
        self.assertNotEqual(result.returncode,0)
        self.assertEqual(self.path.read_bytes(),self.data)


if __name__=="__main__":
    unittest.main()
