"""Échanges atomiques sur fixtures locales, aucune utilisation d'un SDK réel."""
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

M = runpy.run_path(str(Path(__file__).with_name("promote-sdk.py")))
OLD = "1" * 40
NEW = "2" * 40


class PromotionTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.stable = self.root / "ps4-kit"
        self.candidate = self.root / "ps4-kit-candidate"

    def export(self, target, commit, body):
        target.mkdir()
        (target / "lib").mkdir()
        (target / "lib/test.a").write_bytes(body)
        record = dict(schema_version=2, name="PS4 Kit", kit_commit=commit,
                      headers_lock_sha256="3"*64,
                      files={"lib/test.a": {"sha256": hashlib.sha256(body).hexdigest(),
                                           "executable": False}})
        f = target / "sdk-manifest.json"
        f.write_text(json.dumps(record))
        return M["sha"](f)

    def test_plan_and_atomic_rollback(self):
        old = self.export(self.stable, OLD, b"old")
        new = self.export(self.candidate, NEW, b"new")
        plan = M["inspect"](self.stable, new, old, NEW)
        self.assertEqual(M["manifest_hash"](self.stable), old)
        self.assertEqual(M["manifest_hash"](self.candidate), new)
        result = M["apply"](plan)
        self.assertEqual(result["status"], "PROMOTED_NOT_CONSUMER_VALIDATED")
        self.assertEqual(M["manifest_hash"](self.stable), new)
        self.assertEqual(M["manifest_hash"](self.candidate), old)
        self.assertEqual((self.stable / "lib/test.a").read_bytes(), b"new")
        with patch.object(M["subprocess"], "run") as git:
            git.return_value.returncode = 0
            rollback = M["inspect"](self.stable, old, new, NEW, rollback=True)
        self.assertEqual(M["apply"](rollback)["status"], "ROLLED_BACK_NOT_CONSUMER_VALIDATED")
        self.assertEqual(M["manifest_hash"](self.stable), old)

    def test_first_export_no_overwrite(self):
        new = self.export(self.candidate, NEW, b"new")
        plan = M["inspect"](self.stable, new, "absent", NEW)
        self.assertFalse(self.stable.exists())
        self.assertIsNone(M["apply"](plan)["rollback_path"])
        self.assertEqual(M["manifest_hash"](self.stable), new)
        self.assertFalse(self.candidate.exists())

    def test_incomplete_or_wrong_commit_keeps_stable(self):
        old = self.export(self.stable, OLD, b"old")
        new = self.export(self.candidate, NEW, b"new")
        with self.assertRaises(ValueError):
            M["inspect"](self.stable, new, old, OLD)
        with self.assertRaises(ValueError):
            M["inspect"](self.stable, new, "absent", NEW)
        (self.candidate / "lib/test.a").write_bytes(b"tampered")
        with self.assertRaises(ValueError):
            M["inspect"](self.stable, new, old, NEW)
        self.assertEqual(M["manifest_hash"](self.stable), old)
        self.assertEqual((self.stable / "lib/test.a").read_bytes(), b"old")

    def test_plan_changed_before_apply_refused(self):
        old = self.export(self.stable, OLD, b"old")
        new = self.export(self.candidate, NEW, b"new")
        plan = M["inspect"](self.stable, new, old, NEW)
        (self.candidate / "sdk-manifest.json").write_text("{}")
        with self.assertRaises(ValueError):
            M["apply"](plan)
        self.assertEqual(M["manifest_hash"](self.stable), old)

    def test_symlink_refusal(self):
        old = self.export(self.stable, OLD, b"old")
        other = self.root / "other"
        new = self.export(other, NEW, b"new")
        self.candidate.symlink_to(other, target_is_directory=True)
        with self.assertRaises(ValueError):
            M["inspect"](self.stable, new, old, NEW)

    def test_rename_noreplace_race_keeps_existing(self):
        self.export(self.stable, OLD, b"old")
        self.export(self.candidate, NEW, b"new")
        with self.assertRaises(OSError):
            M["exchange"](self.stable, self.candidate, False)
        self.assertEqual((self.stable / "lib/test.a").read_bytes(), b"old")
        self.assertEqual((self.candidate / "lib/test.a").read_bytes(), b"new")


if __name__ == "__main__":
    unittest.main()
