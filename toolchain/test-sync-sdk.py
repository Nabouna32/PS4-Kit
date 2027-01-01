# SPDX-License-Identifier: MIT
import pathlib
import runpy
import tempfile
import unittest

M = runpy.run_path(str(pathlib.Path(__file__).with_name("sync-sdk.py")))
OLD = {"commit": "1"*40, "sha256": "a"*64}
NEW = {"commit": "2"*40, "sha256": "b"*64}


class PlanTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.stable = pathlib.Path(temp.name).resolve() / "ps4-kit"
        self.candidate = self.stable.with_name("ps4-kit-candidate")
        self.records = {}

    def plan(self):
        return M["plan"](self.stable, NEW["commit"], self.records.get)

    def test_current_skips_candidate_and_export(self):
        self.records[self.stable] = NEW
        self.records[self.candidate] = OLD
        self.assertEqual(self.plan()["action"], "CURRENT")

    def test_first_export(self):
        self.assertEqual(self.plan()["action"], "EXPORT")

    def test_stale_export(self):
        self.records[self.stable] = OLD
        self.assertEqual(self.plan()["action"], "EXPORT")

    def test_resume_exact_candidate(self):
        self.records.update({self.stable: OLD, self.candidate: NEW})
        self.assertEqual(self.plan()["action"], "CHECK_AND_PROMOTE")

    def test_preserve_other_candidate(self):
        self.records.update({self.stable: OLD, self.candidate: {"commit": "3"*40}})
        self.assertEqual(self.plan()["action"], "ROLLBACK_PRESENT")

    def test_incomplete_candidate_not_ignored(self):
        self.candidate.mkdir()
        with self.assertRaises((ValueError, OSError)):
            M["plan"](self.stable, NEW["commit"])

    def test_redirected_stable_rejected(self):
        self.stable.symlink_to(self.candidate)
        with self.assertRaises(ValueError):
            self.plan()


if __name__ == "__main__":
    unittest.main()
