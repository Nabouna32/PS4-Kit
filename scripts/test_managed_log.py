"""Rétention réelle sur fixtures ; aucun journal de projet ou système touché."""
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import time
import unittest

SCRIPT = Path(__file__).with_name("managed-log.py")
M = runpy.run_path(str(SCRIPT))


class LogTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.env = dict(os.environ)
        for key in ("PS4_KIT_DISK_GUARD", "PS4_KIT_DISK_FD", "PS4_KIT_LOG_TTL_DAYS",
                    "PS4_KIT_LOG_BUDGET_BYTES"):
            self.env.pop(key, None)

    def cli(self, *args):
        return subprocess.run([sys.executable, "-B", SCRIPT, "--root", self.root, *args],
                              capture_output=True, text=True, env=self.env)

    def run_job(self, job, message, code=0):
        result = self.cli("run", job, "--", sys.executable, "-c",
                          f"print({message!r}); import sys; sys.exit({code})")
        self.assertEqual(result.returncode, code, result.stderr)
        self.assertIn(message, result.stdout)
        return json.loads((self.root / ("." + job + "-log.json")).read_text())

    def test_small_output_visible_before_command_finishes(self):
        release = self.root / "release"
        code = ("from pathlib import Path; import sys,time; "
                "print('ready', flush=True); "
                "p=Path(sys.argv[1]); "
                "exec('while not p.exists(): time.sleep(0.02)')")
        proc = subprocess.Popen([sys.executable, "-B", SCRIPT, "--root", self.root,
                                 "run", "build", "--", sys.executable, "-c", code, release],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=self.env)
        active = self.root / "build.running.log"
        deadline = time.monotonic() + 5
        try:
            while time.monotonic() < deadline:
                if active.exists() and active.read_bytes() == b"ready\n":
                    break
                time.sleep(0.02)
            self.assertEqual(active.read_bytes(), b"ready\n")
            self.assertIsNone(proc.poll(), "La commande doit encore être active")
        finally:
            release.touch()
            try:
                stdout, stderr = proc.communicate(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.communicate()
                raise
        self.assertEqual(proc.returncode, 0, stderr)
        self.assertIn(b"ready\n", stdout)
        self.assertEqual((self.root / "build.log").read_bytes(), b"ready\n")

    def test_latest_failure_preserved_and_success_resolves(self):
        first = self.run_job("build", "first error", 7)
        self.assertEqual(first["status"], "failure")
        self.assertEqual(first["returncode"], 7)
        self.assertIn("first error", (self.root / "build.log").read_text())
        plan = M["plan"](self.root, 7, 1, now=time.time()+20*86400)
        self.assertEqual(plan["actions"], [])
        self.assertTrue(plan["over_budget_protected"])
        second = self.run_job("build", "fixed")
        self.assertEqual(second["status"], "success")
        self.assertEqual(second["sha256"], M["sha"](self.root / "build.log"))
        self.assertEqual((self.root / "build.log").read_text(), "fixed\n")
        self.assertFalse((self.root / "build.running.log").exists())

    def test_expired_success_only_and_proof_preserved(self):
        self.run_job("configure", "completed")
        self.run_job("build", "failed", 1)
        now = time.time() + 15*86400
        plan = M["plan"](self.root, 14, 1000000000, now=now)
        self.assertEqual([(a["job"], a["reason"]) for a in plan["actions"]], [("configure", "ttl")])
        self.assertTrue((self.root / "configure.log").exists())
        M["prune"](self.root, plan)
        self.assertFalse((self.root / "configure.log").exists())
        self.assertTrue((self.root / "build.log").exists())
        proof = json.loads((self.root / ".configure-log.json").read_text())
        self.assertTrue(proof["retired"])
        self.assertEqual(len(proof["sha256"]), 64)

    def test_quota_pin_running_and_unknown(self):
        self.run_job("configure", "completed")
        self.run_job("build", "second")
        (self.root / "kit-test.log").write_bytes(b"unknown")
        (self.root / "build.running.log").write_bytes(b"active")
        plan = M["plan"](self.root, 14, 1, pinned=("configure",))
        self.assertEqual(plan["actions"], [])
        self.assertTrue(plan["over_budget_protected"])
        plan = M["plan"](self.root, 14, 1)
        self.assertEqual([a["job"] for a in plan["actions"]], ["configure"])
        self.assertEqual(plan["actions"][0]["reason"], "quota")
        self.assertTrue((self.root / "kit-test.log").exists())

    def test_changed_log_refuses_retirement(self):
        self.run_job("build", "completed")
        plan = M["plan"](self.root, 14, 1)
        path = self.root / "build.log"
        path.write_text("changed")
        with self.assertRaises(ValueError):
            M["prune"](self.root, plan)
        self.assertEqual(path.read_text(), "changed")

    def test_interrupted_recovery_and_symlink_refusal(self):
        (self.root / "build.running.log").write_text("interrupted")
        record = M["finish"](self.root, "build", None)
        self.assertEqual(record["status"], "interrupted")
        self.assertEqual((self.root / "build.log").read_text(), "interrupted")
        unrelated = self.root / "other"
        unrelated.write_text("keep")
        (self.root / "configure.log").symlink_to(unrelated)
        with self.assertRaises(ValueError):
            M["plan"](self.root, 14, 1)
        self.assertEqual(unrelated.read_text(), "keep")

    def test_apply_requires_guard_and_read_only_plan(self):
        self.run_job("configure", "success")
        result = self.cli("--budget-bytes", "1", "sweep")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(len(json.loads(result.stdout)["actions"]), 1)
        result = self.cli("--budget-bytes", "1", "sweep", "--apply")
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue((self.root / "configure.log").exists())

    def test_pin_and_invalid_policy_refuse_before_command(self):
        self.run_job("build", "fixed")
        for options in (("--pin", "build"), ("--ttl-days", "1")):
            result = self.cli(*options, "run", "build", "--", sys.executable, "-c",
                              "raise SystemExit(99)")
            self.assertNotEqual(result.returncode, 99)
            self.assertEqual((self.root / "build.log").read_text(), "fixed\n")


if __name__ == "__main__":
    unittest.main()
