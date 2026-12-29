"""Tests de promotion des fournisseurs, sans mutation du SDK du poste."""
import hashlib
from pathlib import Path
import runpy
import tempfile
import unittest

M = runpy.run_path(str(Path(__file__).with_name("promote-provider.py")))


class ProviderPromotionTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.family = Path(tmp.name).resolve() / "ps4-kit-test"
        self.family.mkdir()
        self.active = self.family / "active"
        self.candidate = self.family / "candidate"

    def package(self, root, data, mode="debug", nested=""):
        prefix = root / mode / nested
        (prefix / "share").mkdir(parents=True)
        (prefix / "lib").mkdir()
        lib = prefix / "lib/libtest.a"
        lib.write_bytes(data)
        manifest = prefix / "share/test-artifacts.sha256"
        manifest.write_text(hashlib.sha256(data).hexdigest() + "  ./lib/libtest.a\n")
        return {manifest.relative_to(root).as_posix(): M["digest"](manifest)}

    def test_plan_and_exchange_then_rollback(self):
        old = self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        plan = M["inspect"](self.family, new, old)
        self.assertEqual(M["verify"](self.active, old), 2)
        self.assertEqual(M["apply"](plan)["rollback"], str(self.candidate))
        self.assertEqual(M["verify"](self.active, new), 2)
        self.assertEqual(M["verify"](self.candidate, old), 2)
        M["apply"](M["inspect"](self.family, old, new))
        self.assertEqual(M["verify"](self.active, old), 2)

    def test_initial_multi_profile_closure(self):
        new = {}
        for mode in ("debug", "release"):
            for name in ("first", "second"):
                new.update(self.package(self.candidate, mode.encode()+name.encode(), mode, name))
        plan = M["inspect"](self.family, new, None)
        self.assertEqual(plan["incoming_files"], 8)
        self.assertIsNone(M["apply"](plan)["rollback"])
        self.assertFalse(self.candidate.exists())
        self.assertEqual(M["verify"](self.active, new), 8)

    def test_tamper_after_plan_keeps_active(self):
        old = self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        plan = M["inspect"](self.family, new, old)
        (self.candidate / "debug/lib/libtest.a").write_bytes(b"tamper")
        with self.assertRaises(ValueError):
            M["apply"](plan)
        self.assertEqual(M["verify"](self.active, old), 2)

    def test_extra_file_and_symlink_refused(self):
        old = self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        extra = self.candidate / "unknown"
        extra.write_text("not managed")
        with self.assertRaises(ValueError):
            M["inspect"](self.family, new, old)
        extra.unlink()
        extra.symlink_to(self.active)
        with self.assertRaises(ValueError):
            M["inspect"](self.family, new, old)

    def test_incomplete_profiles_refused(self):
        old = self.package(self.active, b"old")
        old.update(self.package(self.active, b"release", "release"))
        new = self.package(self.candidate, b"new")
        with self.assertRaises(ValueError):
            M["inspect"](self.family, new, old)

    def test_path_escape_and_duplicate_refused(self):
        sha = "a"*64
        for path in ("../share/test-artifacts.sha256", "debug/../share/test-artifacts.sha256",
                     "debug/share/unknown", "debug/share//test-artifacts.sha256"):
            with self.assertRaises(ValueError):
                M["parse_specs"]([path + "=" + sha])
        value = "debug/share/test-artifacts.sha256=" + sha
        with self.assertRaises(ValueError):
            M["parse_specs"]([value, value])
        old = self.package(self.active, b"old")
        self.package(self.candidate, b"new")
        mf = self.candidate / "debug/share/test-artifacts.sha256"
        mf.write_text(sha + "  ../../outside\n")
        with self.assertRaises(ValueError):
            M["inspect"](self.family, {"debug/share/test-artifacts.sha256": M["digest"](mf)}, old)

    def test_first_export_refuses_existing_active(self):
        self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        with self.assertRaises(ValueError):
            M["inspect"](self.family, new, None)


if __name__ == "__main__":
    unittest.main()

