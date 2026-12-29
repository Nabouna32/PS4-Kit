#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import copy
import hashlib
import json
from pathlib import Path
import runpy
import unittest

API = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def encoded(value):
    return (json.dumps(value, indent=2) + "\n").encode()


def sha(value):
    return hashlib.sha256(value).hexdigest()


class DeltaTests(unittest.TestCase):
    def setUp(self):
        self.old = {"schema_version": 2, "name": "PS4 Kit", "kit_commit": "a"*40,
                    "files": {"lib/libc.a": {"sha256": "1"*64, "executable": False}},
                    "abi": "known"}
        self.new = copy.deepcopy(self.old)
        self.new["kit_commit"] = "b"*40
        self.add = {"include/ps4-kit/new_api.hpp": {"sha256": "2"*64, "executable": False}}
        self.new["files"].update(copy.deepcopy(self.add))
        self.proof = {"schema_version": 1,
                      "reference": {"commit":"a"*40,"manifest_sha256":sha(encoded(self.old))},
                      "candidate": {"commit":"b"*40,"manifest_sha256":sha(encoded(self.new))},
                      "added": self.add, "unchanged_files": 1}

    def verify(self, repin=False):
        if repin:
            self.proof["candidate"]["manifest_sha256"] = sha(encoded(self.new))
        API["prove_delta"](encoded(self.new), self.proof,
                           self.proof["reference"]["manifest_sha256"],
                           self.proof["candidate"]["manifest_sha256"])

    def test_exact_delta(self):
        self.verify()

    def test_existing_archive_changed(self):
        self.new["files"]["lib/libc.a"]["sha256"] = "3"*64
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_abi_changed(self):
        self.new["abi"] = "changed"
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_unknown_addition(self):
        self.new["files"]["lib/foo.a"] = {"sha256": "3"*64, "executable": False}
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_tampered_header(self):
        self.new["files"]["include/ps4-kit/new_api.hpp"]["sha256"] = "3"*64
        with self.assertRaises(ValueError):
            self.verify(True)

    def test_unpinned_candidate(self):
        self.new["kit_commit"] = "c"*40
        with self.assertRaises(ValueError):
            self.verify()


if __name__ == "__main__":
    unittest.main()
