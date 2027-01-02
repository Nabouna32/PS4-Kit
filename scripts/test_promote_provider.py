"""Tests de promotion des fournisseurs, sans mutation du SDK du poste."""
import hashlib
import os
import time
from unittest.mock import patch
from pathlib import Path
import runpy
import tempfile
import unittest

M = runpy.run_path(str(Path(__file__).with_name("promote-provider.py")))
L = runpy.run_path(str(Path(__file__).with_name("promote-provider-layout.py")))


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

    def test_inventory_is_independent_of_promotion(self):
        reader = runpy.run_path(str(Path(__file__).with_name("provider-inventory.py")))
        self.assertNotIn("SDK", reader)
        self.assertNotIn("apply", reader)
        self.assertIs(M["verified_inventory"], M["INVENTORY"]["verified_inventory"])
        specs = self.package(self.candidate, b"archive")
        self.assertEqual(reader["verified_inventory"](self.candidate, specs),
                         M["verified_inventory"](self.candidate, specs))
        (self.candidate / "debug/lib/libtest.a").write_bytes(b"modified")
        for verify in (reader["verified_inventory"], M["verified_inventory"]):
            with self.assertRaisesRegex(ValueError, "Artefact modifié"):
                verify(self.candidate, specs)

    def split_host_fixture(self):
        revision = "a"*40
        source = self.family / revision
        specs = self.package(source, b"debug")
        specs.update(self.package(source, b"release", "release"))
        staging = self.family / "host-preparation"
        host_specs = self.package(staging, b"host", "host")
        key = next(iter(host_specs))
        marker = staging / "host/share/test-profile"
        marker.write_text("host\n")
        manifest = staging / key
        manifest.write_text(manifest.read_text() + M["digest"](marker) + "  ./share/test-profile\n")
        fingerprint = M["digest"](manifest)
        host = self.family / fingerprint
        staging.rename(host)
        specs[key] = fingerprint
        return revision, source, host, specs

    def test_split_host_source_is_explicit_and_preserves_sources(self):
        revision, source, host, specs = self.split_host_fixture()
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs)
        expected = L["plan"](self.family, revision, specs, split_host=True)
        self.assertEqual(expected["host_source"], str(host))
        self.assertTrue(expected["legacy_split_host"])
        self.assertEqual(expected["files"], 7)
        mode = (host/"host/lib/libtest.a").stat().st_mode
        result = L["promote"](expected)
        self.assertTrue(result["source_preserved"])
        self.assertEqual(M["verified_inventory"](self.active, specs),
                         L["legacy_inventory"](source, specs, {}, split_host=True))
        self.assertEqual((self.active/"host/lib/libtest.a").stat().st_mode, mode)
        self.assertEqual((host/"host/lib/libtest.a").read_bytes(), b"host")
        self.assertFalse(self.candidate.exists())

    def test_split_host_rejects_bad_identity_and_injected_host_in_target(self):
        revision, source, host, specs = self.split_host_fixture()
        bad = dict(specs, **{"host/share/test-artifacts.sha256": "b"*64})
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, bad, split_host=True)
        self.package(source, b"unexpected", "host")
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs, split_host=True)
        self.assertFalse(self.active.exists())

    def test_split_host_rejects_missing_or_wrong_profile_and_modified_plan(self):
        revision, source, host, specs = self.split_host_fixture()
        expected = L["plan"](self.family, revision, specs, split_host=True)
        marker = host / "host/share/test-profile"
        marker.write_text("release\n")
        with self.assertRaises(ValueError):
            L["promote"](expected)
        marker.write_text("host\n")
        with self.assertRaises(ValueError):
            L["promote"](dict(expected, host_source=str(source)))
        self.assertFalse(self.active.exists())
        self.assertFalse(self.candidate.exists())

    def test_split_host_rejects_wrong_marker_even_with_exact_new_manifest(self):
        revision, source, host, specs = self.split_host_fixture()
        marker = host / "host/share/test-profile"
        marker.write_text("release\n")
        manifest = host / "host/share/test-artifacts.sha256"
        rows = manifest.read_text().splitlines()
        manifest.write_text("\n".join(M["digest"](marker) + "  ./share/test-profile"
                                       if row.endswith("  ./share/test-profile") else row
                                       for row in rows) + "\n")
        fingerprint = M["digest"](manifest)
        host.rename(self.family / fingerprint)
        specs["host/share/test-artifacts.sha256"] = fingerprint
        with self.assertRaisesRegex(ValueError, "Marqueur du profil hôte"):
            L["plan"](self.family, revision, specs, split_host=True)
        self.assertFalse(self.active.exists())

    def test_split_host_rejects_redirect_and_common_layout(self):
        revision, source, host, specs = self.split_host_fixture()
        real_host = self.family / "different"
        host.rename(real_host)
        host.symlink_to(real_host, target_is_directory=True)
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs, split_host=True)
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs, common_root=True, split_host=True)
        self.assertFalse(self.active.exists())

    def test_squash_record_preserves_old_build_identity(self):
        revision, head, accepted = "a"*40, "b"*40, "c"*40
        record = {"state": "MERGED", "baseRefName": "main",
                  "headRefOid": head, "mergeCommit": {"oid": accepted}}
        edges = {(revision, head), (accepted, "HEAD")}
        L["verify_squash_record"](record, revision, lambda a,b: (a,b) in edges)
        for altered in (dict(record, state="OPEN"), dict(record, baseRefName="test"),
                        dict(record, headRefOid="d"*40),
                        dict(record, mergeCommit={"oid": "d"*40})):
            with self.assertRaises(ValueError):
                L["verify_squash_record"](altered, revision, lambda a,b: (a,b) in edges)

    def test_exact_legacy_layout_preserves_source_and_timestamps(self):
        revision = "a"*40
        source = self.family / revision
        specs = self.package(source, b"old")
        specs.update(self.package(source, b"release", "release"))
        lib = source / "debug/lib/libtest.a"
        before = lib.stat().st_mtime_ns
        expected = L["plan"](self.family, revision, specs)
        self.assertFalse(self.active.exists())
        self.assertFalse(self.candidate.exists())
        result = L["promote"](expected)
        self.assertTrue(result["source_preserved"])
        self.assertEqual(M["verify"](source, specs), 4)
        self.assertEqual(M["verify"](self.active, specs), 4)
        self.assertEqual((self.active/"debug/lib/libtest.a").stat().st_mtime_ns, before)
        self.assertFalse(self.candidate.exists())
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs)

    def test_legacy_layout_keeps_only_explicit_verified_notes_outside_package(self):
        revision = "a"*40
        source = self.family / revision
        specs = self.package(source, b"old")
        note = source / "debug-consumer.log"
        note.write_text("test proof")
        notes = {"debug-consumer.log": M["digest"](note)}
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs)
        expected = L["plan"](self.family, revision, specs, notes)
        note.write_text("modified")
        with self.assertRaises(ValueError):
            L["promote"](expected)
        note.write_text("test proof")
        result = L["promote"](expected)
        self.assertTrue(result["source_preserved"])
        self.assertEqual(M["digest"](note), notes[note.name])
        self.assertFalse((self.active/note.name).exists())
        self.assertEqual(M["verify"](self.active, specs), 2)
        with self.assertRaises(ValueError):
            L["parse_notes"](["debug/../../bad.log="+"a"*64])

    def test_legacy_layout_refuses_changed_unknown_and_redirected_inputs(self):
        revision = "a"*40
        source = self.family / revision
        specs = self.package(source, b"old")
        expected = L["plan"](self.family, revision, specs)
        extra = source / "unknown"
        extra.write_text("not attested")
        with self.assertRaises(ValueError):
            L["promote"](expected)
        extra.unlink()
        extra.symlink_to(source/"debug/lib/libtest.a")
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs)
        extra.unlink()
        (source/"debug/lib/libtest.a").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            L["promote"](expected)
        self.assertFalse(self.active.exists())
        self.assertFalse(self.candidate.exists())
        with self.assertRaises(ValueError):
            L["plan"](self.family, "../invalid", specs)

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

    def test_preserve_unchanged_archive_and_refresh_changed_header(self):
        specs = []
        before = 1_600_000_000_000_000_000
        for root, content in ((self.active, b"old"), (self.candidate, b"new")):
            self.package(root, b"same archive")
            prefix = root / "debug"
            lib = prefix / "lib/libtest.a"
            header = prefix / "include/test.h"
            header.parent.mkdir()
            header.write_bytes(content)
            manifest = prefix / "share/test-artifacts.sha256"
            manifest.write_text(manifest.read_text() + M["digest"](header) + "  ./include/test.h\n")
            specs.append({manifest.relative_to(root).as_posix(): M["digest"](manifest)})
            os.utime(lib, ns=(before, before if root == self.active else before + 100_000))
            os.utime(header, ns=(before, before))
        plan = M["inspect"](self.family, specs[1], specs[0])
        self.assertEqual((self.candidate / "debug/lib/libtest.a").stat().st_mtime_ns, before + 100_000)
        start = time.time_ns()
        result = M["apply"](plan)
        self.assertEqual((result["mtime_preserved"], result["mtime_refreshed"]), (1, 2))
        self.assertEqual((self.active / "debug/lib/libtest.a").stat().st_mtime_ns, before)
        self.assertGreaterEqual((self.active / "debug/include/test.h").stat().st_mtime_ns, start)
        self.assertEqual(M["verify"](self.active, specs[1]), 3)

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

    def test_common_header_only_single_package(self):
        package = self.candidate / "common"
        (package / "include").mkdir(parents=True)
        (package / "share").mkdir()
        (package / "include/test.hpp").write_text("// header")
        (package / "share/test-profile").write_text("header-only\n")
        manifest = package / "share/test-artifacts.sha256"
        def attest():
            manifest.write_text("".join(
                f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(package)}\n"
                for p in sorted(package.rglob("*")) if p.is_file() and p != manifest))
            return {"common/share/test-artifacts.sha256": hashlib.sha256(manifest.read_bytes()).hexdigest()}
        specs = attest()
        self.assertEqual(M["parse_specs"]([f"{k}={v}" for k,v in specs.items()]), specs)
        self.assertEqual(M["verify"](self.candidate, specs), 3)
        (package / "include/test.hpp").write_bytes(b"bad" + bytes([0]))
        with self.assertRaisesRegex(ValueError, "binaire"):
            M["verify"](self.candidate, attest())
        (package / "include/test.hpp").write_text("// restored")
        (package / "lib").mkdir()
        (package / "lib/libtest.a").write_bytes(b"archive")
        with self.assertRaisesRegex(ValueError, "non header-only"):
            M["verify"](self.candidate, attest())
        with self.assertRaises(ValueError):
            M["parse_specs"](["common/share/test-artifacts.sha256="+"a"*64,
                              "debug/share/test-artifacts.sha256="+"b"*64])
        (package / "lib/libtest.a").unlink()
        specs = attest()
        self.assertIsNone(M["apply"](M["inspect"](self.family, specs, None))["rollback"])
        self.assertEqual(M["verify"](self.active, specs), 3)

    def common_root_fixture(self, revision, label="nlohmann-json"):
        source = self.family / revision
        (source / "include").mkdir(parents=True)
        (source / "include/test.hpp").write_text("// header")
        (source / "share").mkdir()
        (source / "share" / (label + "-profile")).write_text("header-only\n")
        for path in M["COMMON_METADATA"].get(label, ()):
            f = source / path
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text("# metadata")
        notice = source / "share/licenses" / label / "LICENSE"
        notice.parent.mkdir(parents=True)
        notice.write_text("Test license")
        return source

    def common_root_specs(self, source, label="nlohmann-json"):
        manifest = source / "share" / (label + "-artifacts.sha256")
        manifest.write_text("".join(
            f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(source)}\n"
            for p in sorted(source.rglob("*")) if p.is_file() and p != manifest))
        return {"common/" + manifest.relative_to(source).as_posix(): M["digest"](manifest)}

    def test_legacy_common_root_is_explicit_and_preserves_every_file(self):
        revision = "a"*40
        source = self.common_root_fixture(revision)
        specs = self.common_root_specs(source)
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs)
        expected = L["plan"](self.family, revision, specs, common_root=True)
        self.assertTrue(expected["legacy_common_root"])
        self.assertFalse(self.active.exists())
        result = L["promote"](expected)
        self.assertTrue(result["source_preserved"])
        self.assertEqual(M["verify"](self.active, specs), expected["files"])
        self.assertEqual(L["legacy_inventory"](source, specs, {}, True),
                         M["verified_inventory"](self.active, specs))

    def test_legacy_common_root_refuses_binary_exec_and_extra_files(self):
        revision = "a"*40
        source = self.common_root_fixture(revision, "utfcpp")
        specs = self.common_root_specs(source, "utfcpp")
        unknown = source / "untracked"
        unknown.write_text("unknown")
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs, common_root=True)
        unknown.unlink()
        header = source / "include/test.hpp"
        header.chmod(0o755)
        with self.assertRaisesRegex(ValueError, "exécutable"):
            L["plan"](self.family, revision, specs, common_root=True)
        header.chmod(0o644)
        header.write_bytes(b"bad" + bytes([0]))
        with self.assertRaisesRegex(ValueError, "binaire"):
            L["plan"](self.family, revision, self.common_root_specs(source, "utfcpp"), common_root=True)
        header.write_text("// restored")
        specs = self.common_root_specs(source, "utfcpp")
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, specs, {"note.log":"a"*64}, common_root=True)
        with self.assertRaises(ValueError):
            L["plan"](self.family, revision, {"debug/share/utfcpp-artifacts.sha256":"a"*64}, common_root=True)
        self.assertFalse(self.active.exists())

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

    def promoted(self):
        old = self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        M["apply"](M["inspect"](self.family, new, old))
        return list(new.values()), list(old.values())

    def test_retirement_requires_link_and_unreferenced_rollback(self):
        new, old = self.promoted()
        plan = M["retirement_plan"](self.family, new, new, [])
        self.assertEqual(plan["files"], 2)
        self.assertTrue(self.candidate.exists())
        self.assertIsNone(M["retirement_plan"](self.family, [], new, []))
        self.assertIsNone(M["retirement_plan"](self.family, new, [], []))
        self.assertIsNone(M["retirement_plan"](self.family, new, new, old))
        self.assertIsNone(M["retirement_plan"](self.family, new, new, [hashlib.sha256(b"old").hexdigest()]))
        self.assertIsNone(M["retirement_plan"](self.family, new, new, [str(self.candidate)]))
        with patch.dict(os.environ, {"PS4_KIT_DISK_FD": ""}):
            with self.assertRaises(ValueError):
                M["retire"](self.family, new, new, [], apply=True)
        self.assertTrue(self.candidate.exists())

    def test_retirement_applies_only_to_attested_rollback(self):
        new, old = self.promoted()
        guard = {"volume": lambda _: (None, "fixture"), "acquire": lambda _: None}
        with patch.dict(os.environ, {"PS4_KIT_DISK_FD": "fixture"}), \
                patch.object(runpy, "run_path", return_value=guard), \
                patch.dict(M["SDK"], {"repo_main": lambda: "fixture-main"}):
            result = M["retire"](self.family, new, new, [], apply=True)
        self.assertEqual(result["status"], "RETIRED")
        self.assertFalse(self.candidate.exists())
        self.assertTrue(self.active.exists())
        self.assertIsNone(M["retirement_plan"](self.family, new, new, []))

    def test_retirement_preserves_unpromoted_candidate(self):
        old = self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        self.assertIsNone(M["retirement_plan"](self.family, list(new.values()), list(new.values()), []))
        self.assertEqual(M["verify"](self.candidate, new), 2)
        self.assertEqual(M["verify"](self.active, old), 2)

    def test_retirement_refuses_tamper_and_unrelated_transaction(self):
        new, old = self.promoted()
        (self.candidate/"unexpected").write_text("preserve")
        with self.assertRaises(ValueError):
            M["retirement_plan"](self.family, new, new, [])
        self.assertTrue((self.candidate/"unexpected").exists())

    def test_retirement_preserves_profile_or_subpackage_without_link(self):
        old, new = {}, {}
        for mode in ("debug", "release"):
            for name in ("first", "second"):
                for dest, result, generation in ((self.active, old, b"old"), (self.candidate, new, b"new")):
                    result.update(self.package(dest, mode.encode()+name.encode()+generation, mode, name))
        M["apply"](M["inspect"](self.family, new, old))
        linked = [v for k,v in new.items() if k.startswith("debug/")]
        self.assertIsNone(M["retirement_plan"](self.family, linked, linked, []))
        self.assertIsNone(M["retirement_plan"](self.family, list(new.values()), linked[:1], []))
        self.assertEqual(M["retirement_plan"](self.family, list(new.values()), linked, [])["files"], 8)

    def host_append(self):
        current = self.package(self.active,b"debug")
        current.update(self.package(self.active,b"release","release"))
        host = self.package(self.candidate,b"host","host")
        manifest = self.candidate/next(iter(host))
        marker = manifest.parent/"test-profile"
        marker.write_text("host\n")
        manifest.write_text(manifest.read_text()+M["digest"](marker)+"  ./share/test-profile\n")
        host[next(iter(host))]=M["digest"](manifest)
        return current,host

    def test_add_host_preserves_exact_target_inode_and_no_rollback(self):
        current,host=self.host_append()
        debug=self.active/"debug/lib/libtest.a"
        identity=debug.stat()
        plan=M["inspect_append_host"](self.family,host,current)
        self.assertEqual(M["apply_append_host"](plan)["status"],"HOST_ADDED_TARGETS_UNCHANGED")
        self.assertEqual(debug.stat().st_ino,identity.st_ino)
        self.assertEqual(debug.stat().st_mtime_ns,identity.st_mtime_ns)
        self.assertEqual(M["verify"](self.active,{**current,**host}),7)
        self.assertFalse(self.candidate.exists())
        self.assertIsNone(M["receipt"](self.family))

    def test_add_host_refuses_changed_profile_or_existing_host(self):
        current,host=self.host_append()
        with self.assertRaises(ValueError):
            M["inspect_append_host"](self.family,host,dict(list(current.items())[:1]))
        marker=self.candidate/"host/share/test-profile"
        marker.write_text("release\n")
        manifest=self.candidate/next(iter(host))
        manifest.write_text(manifest.read_text().splitlines()[0]+"\n"+M["digest"](marker)+"  ./share/test-profile\n")
        host[next(iter(host))]=M["digest"](manifest)
        with self.assertRaisesRegex(ValueError,"Marqueur"):
            M["inspect_append_host"](self.family,host,current)
        self.assertFalse((self.active/"host").exists())

    def test_first_export_refuses_existing_active(self):
        self.package(self.active, b"old")
        new = self.package(self.candidate, b"new")
        with self.assertRaises(ValueError):
            M["inspect"](self.family, new, None)


if __name__ == "__main__":
    unittest.main()
