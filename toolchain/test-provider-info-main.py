#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("provider-info-main.py")))


class ProviderInfoMain(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.source = self.root / "source"
        self.sdk = self.root / "sdk"
        self.source.mkdir()
        self.sdk.mkdir()
        (self.sdk / "sdk-manifest.json").write_text("witness")
        self.expected = hashlib.sha256(b"witness").hexdigest()
        self.git("init", "-b", "main")
        self.git("config", "user.name", "Test")
        self.git("config", "user.email", "test@example.invalid")
        self.script = self.source / "ps4-kit"
        self.script.write_text('#!/usr/bin/env python3\nimport json,sys\n'
                               'a=sys.argv\n'
                               'print(json.dumps({"schema_version":1,"mode":a[a.index("--pkg-config-args")+1],"sdk_manifest_sha256":a[a.index("--expect-manifest-sha256")+1],"trusted":True}))\n')
        self.script.chmod(0o755)
        self.git("add", "ps4-kit")
        self.git("commit", "-m", "Witness")
        self.main = self.git("rev-parse", "HEAD")
        self.git("update-ref", "refs/remotes/origin/main", self.main)

    def git(self, *args):
        return subprocess.check_output(["git", "-C", str(self.source), *args],
                                       text=True, stderr=subprocess.PIPE).strip()

    def query(self):
        return API["provider_info"](self.source, self.sdk, ["taglib"], "debug", self.expected)

    def test_dev_branch_and_dirty_script_not_executed(self):
        self.git("switch", "-c", "dev")
        self.script.write_text("#!/bin/sh\nexit 99\n")
        self.git("add", "ps4-kit")
        self.git("commit", "-m", "Untrusted alternate branch")
        self.script.write_text("#!/bin/sh\nexit 88\n")
        before = self.git("status", "--porcelain")
        self.assertTrue(self.query()["trusted"])
        self.assertEqual(self.git("status", "--porcelain"), before)
        self.assertNotEqual(self.git("rev-parse", "HEAD"), self.main)

    def test_incorrect_manifest_rejected_before_archive(self):
        (self.sdk / "sdk-manifest.json").write_text("modified")
        with self.assertRaisesRegex(ValueError, "Manifeste SDK différent"):
            self.query()

    def test_symlink_in_main_archive_rejected(self):
        (self.source / "redirect").symlink_to(self.sdk)
        self.git("add", "redirect")
        self.git("commit", "-m", "Redirect")
        self.git("update-ref", "refs/remotes/origin/main", self.git("rev-parse", "HEAD"))
        with self.assertRaisesRegex(ValueError, "entrée non régulière"):
            self.query()

    def replace_main_script(self, before_report):
        raw = self.script.read_text()
        self.script.write_text(raw.replace("a=sys.argv\n", "a=sys.argv\n" + before_report + "\n"))
        self.git("add", "ps4-kit")
        self.git("commit", "-m", "New witness")
        self.git("update-ref", "refs/remotes/origin/main", self.git("rev-parse", "HEAD"))

    def test_main_change_during_proof_rejected(self):
        self.replace_main_script(
            "import subprocess;subprocess.run([" + repr("git") + "," + repr("-C") + "," +
            repr(str(self.source)) + "," + repr("update-ref") + "," + repr("refs/remotes/origin/main") +
            "," + repr(self.main) + "],check=True)")
        with self.assertRaisesRegex(ValueError, "main modifiée"):
            self.query()

    def test_manifest_change_during_proof_rejected(self):
        self.replace_main_script("from pathlib import Path;Path(" +
                                 repr(str(self.sdk / "sdk-manifest.json")) +
                                 ").write_text('modified')")
        with self.assertRaisesRegex(ValueError, "SDK modifié"):
            self.query()

    def test_invalid_report_rejected(self):
        self.replace_main_script("print('not JSON');sys.exit(0)")
        with self.assertRaises(ValueError):
            self.query()

    def test_missing_main_ref_rejected(self):
        self.git("update-ref", "-d", "refs/remotes/origin/main")
        with self.assertRaises(subprocess.CalledProcessError):
            self.query()

    def test_subdirectory_not_repository_root(self):
        sub = self.source / "sub"
        sub.mkdir()
        with self.assertRaisesRegex(ValueError, "racine"):
            API["provider_info"](sub, self.sdk, ["taglib"], "debug", self.expected)


if __name__ == "__main__":
    unittest.main()
