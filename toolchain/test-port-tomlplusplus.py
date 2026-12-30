#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("install_port", Path(__file__).with_name("install-port.py"))
PORT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PORT)


class TomlPortTests(unittest.TestCase):
    def test_metadata_and_cache(self):
        lock = json.loads(PORT.TOML_LOCK.read_text())
        self.assertEqual(lock["version"], "3.5.3")
        notice = PORT.TOML_LOCK.with_name("tomlplusplus.LICENSE").read_bytes()
        self.assertEqual(hashlib.sha256(notice).hexdigest(), lock["license_sha256"])
        files = PORT.header_metadata(
            {Path("include/toml++/toml.hpp"): b"fixture", Path("licenses/tomlplusplus/LICENSE"): notice},
            lock, "tomlplusplus", "toml++", "tomlplusplus::tomlplusplus",
            "TOML parser and serializer headers", PORT.TOML_LOCK, cxx="cxx_std_17")
        manifest = Path("share/tomlplusplus-artifacts.sha256")
        expected = files.pop(manifest)
        self.assertEqual(expected.decode().splitlines(), [
            f"{hashlib.sha256(data).hexdigest()}  ./{path.as_posix()}"
            for path, data in sorted(files.items(), key=lambda item: item[0].as_posix())])
        self.assertIn(b"INTERFACE_COMPILE_FEATURES cxx_std_17", files[Path("tomlplusplusConfig.cmake")])
        self.assertIn(b"Version: 3.5.3", files[Path("lib/pkgconfig/tomlplusplus.pc")])
        files[manifest] = expected
        with tempfile.TemporaryDirectory() as work:
            package = Path(work).resolve()/"common"
            self.assertEqual(PORT.install(files, package), "Installation terminée")
            self.assertEqual(PORT.install(files, package), "Cache vérifié")
            self.assertEqual(PORT.install(files, package), "Cache vérifié")
            (package/"include/toml++/toml.hpp").write_bytes(b"modified")
            with self.assertRaises(ValueError):
                PORT.install(files, package)

    def test_refuse_wrong_asset(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work).resolve()/"wrong.hpp"
            path.write_text("not toml++")
            with self.assertRaisesRegex(ValueError, "Empreinte incorrecte"):
                PORT.tomlplusplus(path)
            alias = path.with_name("alias.hpp")
            alias.symlink_to(path)
            with self.assertRaisesRegex(ValueError, "non redirigé"):
                PORT.tomlplusplus(alias)


if __name__ == "__main__":
    unittest.main()
