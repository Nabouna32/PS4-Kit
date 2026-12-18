#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Regression tests for SDK relocation path-component matching."""
import importlib.util
from pathlib import Path
import unittest

SCRIPT = Path(__file__).with_name("test-kodi-sdk.py")
SPEC = importlib.util.spec_from_file_location("kodi_sdk_qualification", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class RelocationPathBoundaryTests(unittest.TestCase):
    def setUp(self):
        self.sdk = Path("/tmp/sdk-unwind24")

    def test_exact_prefix_is_rejected(self):
        self.assertTrue(MODULE.references_path("CMAKE_SYSROOT=/tmp/sdk-unwind24", self.sdk))

    def test_child_path_is_rejected(self):
        self.assertTrue(MODULE.references_path("-I/tmp/sdk-unwind24/include", self.sdk))

    def test_linker_path_is_rejected(self):
        self.assertTrue(MODULE.references_path("-Wl,-rpath,/tmp/sdk-unwind24/lib", self.sdk))

    def test_neighbour_with_suffix_is_accepted(self):
        self.assertFalse(MODULE.references_path("/tmp/sdk-unwind24-test/include", self.sdk))

    def test_neighbour_with_longer_component_is_accepted(self):
        self.assertFalse(MODULE.references_path("/tmp/sdk-unwind240/lib", self.sdk))

    def test_unrelated_parent_path_is_accepted(self):
        self.assertFalse(MODULE.references_path("/tmp/other-sdk-unwind24/include", self.sdk))

    def test_exact_path_with_spaces_is_rejected(self):
        sdk = Path("/tmp/sdk with spaces")
        self.assertTrue(MODULE.references_path('CMAKE_SYSROOT="/tmp/sdk with spaces"', sdk))


if __name__ == "__main__":
    unittest.main()
