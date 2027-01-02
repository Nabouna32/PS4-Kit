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


class LLVMEnvironmentTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = pathlib.Path(temp.name).resolve()
        self.local = self.home / "dev/toolchains/llvm-23.1.8/bin"
        self.other = self.home / "other"

    def compilers(self, directory, version, *, cxx=True):
        directory.mkdir(parents=True, exist_ok=True)
        for name in ("clang-23", "clang++-23") if cxx else ("clang-23",):
            path = directory / name
            path.write_text("#!/bin/sh\necho clang version " + version + "\n")
            path.chmod(0o700)

    def test_locked_local_preferred_without_global_path_mutation(self):
        self.compilers(self.local, "23.1.8")
        self.compilers(self.other, "23.1.7")
        env = {"PATH": str(self.other), "PS4_KIT_DISK_GUARD": "required"}
        chosen = M["llvm_environment"](env, self.home, version="23.1.8")
        self.assertEqual(chosen["PATH"], str(self.local) + ":" + str(self.other))
        self.assertEqual(chosen["PS4_KIT_DISK_GUARD"], "required")
        self.assertEqual(env["PATH"], str(self.other))

    def test_path_valid_without_local_install(self):
        self.compilers(self.other, "23.1.8")
        env = {"PATH": str(self.other)}
        self.assertEqual(M["llvm_environment"](env, self.home, version="23.1.8"), env)

    def test_wrong_local_version_does_not_override_valid_path(self):
        self.compilers(self.local, "23.1.7")
        self.compilers(self.other, "23.1.8")
        env = {"PATH": str(self.other)}
        self.assertEqual(M["llvm_environment"](env, self.home, version="23.1.8"), env)

    def test_wrong_version_explicit(self):
        self.compilers(self.other, "23.1.7")
        with self.assertRaisesRegex(ValueError, "23.1.8 requis.*23.1.7"):
            M["llvm_environment"]({"PATH": str(self.other)}, self.home, version="23.1.8")

    def test_missing_cpp_driver_explicit(self):
        self.compilers(self.local, "23.1.8", cxx=False)
        with self.assertRaisesRegex(ValueError, "clang[+][+]-23 absent"):
            M["llvm_environment"]({"PATH": ""}, self.home, version="23.1.8")

    def test_missing_installation_does_not_download(self):
        with self.assertRaisesRegex(ValueError, "aucun téléchargement"):
            M["llvm_environment"]({"PATH": ""}, self.home, version="23.1.8")


class FollowMainTests(unittest.TestCase):
    def setUp(self):
        self.head = OLD["commit"]
        self.remote = NEW["commit"]
        self.clean = True
        self.ci_ok = True
        self.changed = "docs/integration.md"
        self.calls = []

    def git(self, *args):
        self.calls.append(args)
        if args == ("branch", "--show-current"): return "main"
        if args == ("status", "--porcelain"): return "" if self.clean else " M file"
        if args == ("remote", "get-url", "origin"): return "https://github.com/Nabouna32/PS4-Kit.git"
        if args == ("rev-parse", "HEAD"): return self.head
        if args == ("ls-remote", "--heads", "origin", "refs/heads/main"):
            return self.remote + "\trefs/heads/main"
        if args == ("rev-parse", "refs/remotes/origin/main"): return self.remote
        if args[0] == "fetch" or args[0] == "merge-base": return ""
        if args[0] == "diff": return self.changed
        if args[0:2] == ("merge", "--ff-only"):
            self.head = args[2]
            return ""
        raise AssertionError(args)

    def sync(self, active=OLD):
        return M["refresh_checked_main"](active, git=self.git, ci=lambda _: self.ci_ok)

    def test_fast_forward_only_after_ci(self):
        self.assertEqual(self.sync(), self.remote)
        self.assertIn(("merge", "--ff-only", self.remote), self.calls)

    def test_dirty_checkout(self):
        self.clean = False
        with self.assertRaisesRegex(ValueError, "occupé"):
            self.sync()
        self.assertFalse(any(c[0] in ("fetch", "merge") for c in self.calls))

    def test_pending_ci(self):
        self.ci_ok = False
        with self.assertRaisesRegex(ValueError, "CI"):
            self.sync()
        self.assertFalse(any(c[0] in ("fetch", "merge") for c in self.calls))

    def test_sensitive_change_not_activated(self):
        self.changed = "runtime/ps4_runtime.cpp"
        with self.assertRaisesRegex(ValueError, "sensible"):
            self.sync()
        self.assertFalse(any(c[0] == "merge" for c in self.calls))

    def test_current_no_mutation(self):
        self.head = self.remote
        self.assertEqual(self.sync(NEW), self.remote)
        self.assertFalse(any(c[0] in ("fetch", "merge", "diff") for c in self.calls))

    def test_local_main_current_but_export_old(self):
        self.head = self.remote
        self.assertEqual(self.sync(), self.remote)
        self.assertFalse(any(c[0] in ("fetch", "merge") for c in self.calls))
        self.assertTrue(any(c[0] == "diff" for c in self.calls))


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

    def archive_pair(self):
        for path, identity in ((self.stable, NEW), (self.candidate, OLD)):
            path.mkdir()
            (path/"identity.json").write_text(json.dumps(identity))
            (path/"payload").write_text(identity["commit"])
        return lambda path: json.loads((path/"identity.json").read_text())

    def test_archive_preserves_distinct_verified_old_export(self):
        inspect = self.archive_pair()
        archive = M["archive_previous"](self.stable, NEW, OLD, inspect=inspect)
        self.assertEqual(archive.parent, self.stable.parent)
        self.assertEqual(archive.name, "ps4-kit-rollback-" + "1"*12 + "-" + "a"*12)
        self.assertEqual(inspect(archive), OLD)
        self.assertEqual((archive/"payload").read_text(), OLD["commit"])
        self.assertEqual(inspect(self.stable), NEW)
        self.assertFalse(self.candidate.exists())

    def test_archive_collision_does_not_replace(self):
        inspect = self.archive_pair()
        destination = self.stable.with_name("ps4-kit-rollback-" + "1"*12 + "-" + "a"*12)
        destination.mkdir()
        (destination/"precious").write_text("unchanged")
        with self.assertRaisesRegex(ValueError, "déjà présente"):
            M["archive_previous"](self.stable, NEW, OLD, inspect=inspect)
        self.assertEqual((destination/"precious").read_text(), "unchanged")
        self.assertTrue(self.candidate.is_dir())

    def test_archive_race_never_replaces_new_destination(self):
        inspect = self.archive_pair()
        exchange = M["PROMOTE"]["exchange"]

        def appears(target, candidate, had_previous):
            target.mkdir()
            (target/"precious").write_text("race")
            return exchange(target,candidate,had_previous)

        with patch.dict(M["PROMOTE"], {"exchange": appears}):
            with self.assertRaises(OSError):
                M["archive_previous"](self.stable, NEW, OLD, inspect=inspect)
        destination = self.stable.with_name("ps4-kit-rollback-" + "1"*12 + "-" + "a"*12)
        self.assertEqual((destination/"precious").read_text(), "race")
        self.assertEqual(inspect(self.candidate), OLD)
        self.assertEqual(inspect(self.stable), NEW)

    def test_archive_rejects_mismatched_identity(self):
        inspect = self.archive_pair()
        with self.assertRaisesRegex(ValueError, "Identités SDK modifiées"):
            M["archive_previous"](self.stable, OLD, OLD, inspect=inspect)
        self.assertTrue(self.candidate.is_dir())

    def test_archive_rejects_candidate_symlink(self):
        self.stable.mkdir()
        other = self.stable.with_name("other")
        other.mkdir()
        self.candidate.symlink_to(other)
        with self.assertRaisesRegex(ValueError, "Chemins d'archive"):
            M["archive_previous"](self.stable, NEW, OLD, inspect=lambda p: self.fail("inspect"))
        self.assertTrue(self.candidate.is_symlink())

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
        self.archives = []
        def archive(stable, current, previous):
            self.archives.append((stable,current,previous))
            self.records.pop(self.candidate,None)
        def run(command):
            calls.append(command)
            if "export" in command:
                self.records[self.candidate] = NEW
            if "check" in command and fail_check:
                raise RuntimeError("check failed")
            if "--apply" in command:
                previous = self.records.get(self.stable)
                self.records[self.stable] = NEW
                if previous:
                    self.records[self.candidate] = previous
        with patch.dict(M["execute"].__globals__, {"plan": lambda *a: state,
                                                   "manifest": self.records.get,
                                                   "archive_previous": archive}):
            M["execute"](args, NEW["commit"], run)
        return calls

    def test_execution_current_has_no_commands(self):
        self.records[self.stable] = NEW
        self.assertEqual(self.execute_fixture(self.plan()), [])
        self.assertEqual(self.archives, [])

    def test_execution_resumes_candidate_before_promotion(self):
        self.records.update({self.stable: OLD, self.candidate: NEW})
        calls = self.execute_fixture(self.plan())
        self.assertEqual([call[1] for call in calls[:2]], ["verify", "check"])
        self.assertIn("--apply", calls[2])
        self.assertEqual(self.records[self.stable], NEW)
        self.assertEqual(self.archives, [(self.stable, NEW, OLD)])
        self.assertNotIn(self.candidate, self.records)

    def test_execution_check_failure_preserves_stable(self):
        self.records.update({self.stable: OLD, self.candidate: NEW})
        with self.assertRaises(RuntimeError):
            self.execute_fixture(self.plan(), fail_check=True)
        self.assertEqual(self.records[self.stable], OLD)
        self.assertEqual(self.archives, [])

    def test_execution_new_candidate_reuses_local_inputs(self):
        self.records[self.stable] = OLD
        calls = self.execute_fixture(self.plan())
        self.assertEqual([call[1] for call in calls[:3]], ["export", "verify", "check"])
        self.assertIn("--apply", calls[3])
        self.assertEqual(self.records[self.stable], NEW)
        self.assertEqual(self.archives, [(self.stable, NEW, OLD)])
        self.assertNotIn(self.candidate, self.records)


if __name__ == "__main__":
    unittest.main()
