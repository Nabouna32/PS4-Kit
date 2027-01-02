#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests du chemin source verrouillé, sans réseau ni gros disque."""
import hashlib
import io
import os
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch
from urllib.request import Request

API = runpy.run_path(str(Path(__file__).with_name("port-source.py")))
URL = "https://github.com/example/source.tar.gz"
HOSTS = API["GITHUB_REDIRECTS"]
DATA = b"original source test bytes"
EXPECTED = hashlib.sha256(DATA).hexdigest()


class FakeResponse(io.BytesIO):
    def __init__(self, data=DATA, url=URL, status=200, length=None):
        super().__init__(data)
        self.status = status
        self.url = url
        self.headers = {} if length is None else {"Content-Length": length}

    def geturl(self):
        return self.url


class FakeOpener:
    def __init__(self, response):
        self.response = response
        self.calls = 0

    def open(self, request, timeout):
        self.calls += 1
        assert request.full_url == URL and timeout > 0
        return self.response


class SourceTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.archive = self.root / "source.tar.gz"

    def run_download(self, response=None, limit=1024, expected=EXPECTED):
        opener = FakeOpener(response or FakeResponse())
        returned = API["download"](self.archive, URL, expected, HOSTS, opener, limit)
        return returned, opener

    def assert_clean(self):
        self.assertEqual(list(self.root.iterdir()), [])

    def test_registered_source_locks(self):
        for component in API["SOURCES"]:
            with self.subTest(component=component):
                url, digest, hosts = API["read_lock"](component)
                self.assertTrue(url.startswith("https://"))
                self.assertRegex(digest, r"^[a-f0-9]{64}$")
                self.assertTrue(hosts)
        with self.assertRaises(ValueError):
            API["read_lock"]("../unknown")
        with self.assertRaises(ValueError):
            API["read_lock"]("xiph")

    def test_catalog_distinguishes_source_from_port(self):
        report = API["source_catalog"]()
        entries = {entry["component"]: entry for entry in report["sources"]}
        self.assertEqual(len(entries), len(API["SOURCES"]))
        self.assertFalse(report["network_access"])
        self.assertTrue(entries["libmodplug"]["port_command"])
        self.assertFalse(entries["libjxl"]["port_command"])
        self.assertEqual(entries["libpng"]["version"], "1.6.59")
        self.assertEqual(entries["libdvbpsi"]["version"], "1.3.3")
        self.assertEqual(entries["mariadb"]["version"], "3.4.12")
        self.assertFalse(entries["mariadb"]["port_command"])
        url, digest, hosts = API["read_lock"]("mariadb")
        self.assertEqual(hosts, {"dlm.mariadb.com"})
        self.assertTrue(url.startswith("https://dlm.mariadb.com/"))
        self.assertEqual(digest, entries["mariadb"]["sha256"])
        with self.assertRaises(ValueError):
            API["validate_url"]("https://other.example/mariadb.tar.gz", hosts)
        self.assertEqual(entries["libjxl"]["sha256"], API["read_lock"]("libjxl")[1])
        for component in ("taglib", "libass"):
            with self.subTest(component=component):
                data, hosts = API["lock_record"](component)
                self.assertEqual(entries[component]["url"], data["url"])
                self.assertEqual(entries[component]["sha256"], data["sha256"])
                self.assertEqual(entries[component]["version"], data["version"])
                self.assertFalse(entries[component]["port_command"])
                self.assertIn("release-assets.githubusercontent.com", hosts)

    def test_download_atomic_and_reuse(self):
        path, opener = self.run_download(FakeResponse(length=str(len(DATA))))
        self.assertEqual(path, self.archive)
        self.assertEqual(opener.calls, 1)
        self.assertEqual(path.read_bytes(), DATA)
        before = path.stat().st_mtime_ns
        _, opener = self.run_download()
        self.assertEqual(opener.calls, 0)
        self.assertEqual(path.stat().st_mtime_ns, before)
        self.assertEqual(list(self.root.iterdir()), [path])

    def test_existing_different_is_never_replaced(self):
        self.archive.write_bytes(b"keep")
        opener = FakeOpener(FakeResponse())
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            API["download"](self.archive, URL, EXPECTED, HOSTS, opener)
        self.assertEqual(opener.calls, 0)
        self.assertEqual(self.archive.read_bytes(), b"keep")

    def test_wrong_hash_and_partial_leave_no_file(self):
        for response in (FakeResponse(b"other"),
                         FakeResponse(length=str(len(DATA)+1)),
                         FakeResponse(status=206)):
            with self.subTest(response=response), self.assertRaises(ValueError):
                self.run_download(response)
            self.assert_clean()

    def test_size_cap_known_and_streamed(self):
        for response in (FakeResponse(length="1000000"), FakeResponse(),
                         FakeResponse(length="-1")):
            with self.subTest(response=response), self.assertRaisesRegex(ValueError, "budget|Budget"):
                self.run_download(response, limit=4)
            self.assert_clean()

    def test_no_http_or_unexpected_host(self):
        for url in ("http://github.com/example", "https://example.invalid/x",
                    "https://user@github.com/x", "https://github.com:123/x"):
            with self.subTest(url=url), self.assertRaises(ValueError):
                API["validate_url"](url, HOSTS)
        for final in ("http://github.com/source", "https://example.invalid/source"):
            with self.assertRaises(ValueError):
                self.run_download(FakeResponse(url=final))
            self.assert_clean()
        handler = API["LockedRedirect"](HOSTS)
        with self.assertRaises(ValueError):
            handler.redirect_request(Request(URL), None, 302, "redirect", {},
                                     "http://github.com/example")

    def test_symlink_and_noncanonical_parent(self):
        original = self.root/"original"
        original.write_bytes(DATA)
        self.archive.symlink_to(original)
        with self.assertRaisesRegex(ValueError, "redirigé"):
            API["download"](self.archive, URL, EXPECTED, HOSTS, FakeOpener(FakeResponse()))
        self.assertTrue(self.archive.is_symlink())
        target = self.root/"directory"
        target.mkdir()
        alias = self.root/"alias"
        alias.symlink_to(target, target_is_directory=True)
        with self.assertRaises(ValueError):
            API["download"](alias/"source", URL, EXPECTED, HOSTS, FakeOpener(FakeResponse()))

    def test_lost_publish_race_preserves_competing_file(self):
        def other_writer(_src, dest, **_kwargs):
            dest.write_bytes(b"keep")
            raise FileExistsError()
        with patch.object(os, "link", side_effect=other_writer):
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                self.run_download()
        self.assertEqual(self.archive.read_bytes(), b"keep")
        self.assertEqual(list(self.root.iterdir()), [self.archive])

    def test_offline_default_never_connects(self):
        with patch.dict(API["source"].__globals__, {"read_lock": lambda _: (URL, EXPECTED, HOSTS)}):
            with self.assertRaisesRegex(ValueError, "download"):
                API["source"]("utf8proc", self.archive)
            self.assert_clean()
            self.archive.write_bytes(DATA)
            self.assertEqual(API["source"]("utf8proc", self.archive), self.archive)


if __name__ == "__main__":
    unittest.main()
