# SPDX-License-Identifier: MIT
import pathlib
import json
import runpy
import tempfile
import unittest
from argparse import Namespace
from unittest.mock import patch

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

    def identical_pair(self):
        for path, commit in ((self.stable, OLD["commit"]), (self.candidate, "3"*40)):
            path.mkdir()
            (path/"sdk-manifest.json").write_text(json.dumps({"kit_commit":commit,"files":{"lib/a":1}}))
        self.records.update({self.stable: OLD, self.candidate: {"commit":"3"*40,"sha256":"c"*64}})

    def test_identical_rollback_is_distinct_from_changed_rollback(self):
        self.identical_pair()
        self.assertEqual(self.plan()["action"], "ROLLBACK_IDENTICAL")
        (self.candidate/"sdk-manifest.json").write_text(json.dumps({"kit_commit":"3"*40,"files":{"lib/a":2}}))
        self.assertEqual(self.plan()["action"], "ROLLBACK_PRESENT")

    def test_retirement_requires_identical_verified_pair(self):
        self.identical_pair()
        seen=[]
        snap=lambda path, verifier, cache: seen.append(path)
        M["retire_identical"](self.stable, OLD, self.records[self.candidate],
                             inspect=self.records.get, snapshot=snap)
        self.assertEqual(seen,[self.stable,self.candidate])
        self.assertTrue(self.stable.is_dir())
        self.assertFalse(self.candidate.exists())

    def test_retirement_rejects_different_payload(self):
        self.identical_pair()
        (self.candidate/"sdk-manifest.json").write_text(json.dumps({"kit_commit":"3"*40,"files":{"lib/a":2}}))
        with self.assertRaisesRegex(ValueError,"physiquement différent"):
            M["retire_identical"](self.stable, OLD, self.records[self.candidate],
                                  inspect=self.records.get,snapshot=lambda *a:self.fail("snapshot"))
        self.assertTrue(self.candidate.is_dir())

    def test_incomplete_candidate_not_ignored(self):
        self.candidate.mkdir()
        with self.assertRaises((ValueError, OSError)):
            M["plan"](self.stable, NEW["commit"])

    def test_redirected_stable_rejected(self):
        self.stable.symlink_to(self.candidate)
        with self.assertRaises(ValueError):
            self.plan()


    def execute_fixture(self, state, *, fail_check=False):
        args = Namespace(stable=self.stable, runtime=self.stable.parent,
                         workspace=self.stable.parent, c_inputs=self.stable.parent,
                         qualified=self.stable.parent, openorbis_archive=self.stable.parent,
                         mesa_source=self.stable.parent)
        calls = []
        def run(command):
            calls.append(command)
            if "export" in command:
                self.records[self.candidate] = NEW
            if "check" in command and fail_check:
                raise RuntimeError("check failed")
            if "--apply" in command:
                self.records[self.stable] = NEW
        with patch.dict(M["execute"].__globals__, {"plan": lambda *a: state,
                                                   "manifest": self.records.get}):
            M["execute"](args, NEW["commit"], run)
        return calls

    def test_execution_current_has_no_commands(self):
        self.records[self.stable] = NEW
        self.assertEqual(self.execute_fixture(self.plan()), [])

    def test_execution_resumes_candidate_before_promotion(self):
        self.records.update({self.stable: OLD, self.candidate: NEW})
        calls = self.execute_fixture(self.plan())
        self.assertEqual([call[1] for call in calls[:2]], ["verify", "check"])
        self.assertIn("--apply", calls[2])
        self.assertEqual(self.records[self.stable], NEW)

    def test_execution_check_failure_preserves_stable(self):
        self.records.update({self.stable: OLD, self.candidate: NEW})
        with self.assertRaises(RuntimeError):
            self.execute_fixture(self.plan(), fail_check=True)
        self.assertEqual(self.records[self.stable], OLD)

    def test_execution_new_candidate_reuses_local_inputs(self):
        self.records[self.stable] = OLD
        calls = self.execute_fixture(self.plan())
        self.assertEqual([call[1] for call in calls[:3]], ["export", "verify", "check"])
        self.assertIn("--apply", calls[3])
        self.assertEqual(self.records[self.stable], NEW)


if __name__ == "__main__":
    unittest.main()
