#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Régressions de relocalisation physique sans modification des preuves."""
import contextlib
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from historical_provider_layout import (RELOCATIONS, COMMON_ROOT_RELOCATIONS, HOST_RELOCATIONS, historical_path, relocated_path,
                                         resolve_manifest, verify_manifest)


class RelocationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name).resolve()
        family = "ps4-kit-libdvdnav"
        revision, name = RELOCATIONS[family]
        self.relative = f"{family}/{revision}/debug/share/{name}-artifacts.sha256"
        self.old = self.root / self.relative
        self.active = self.root / family / "active/debug/share" / (name + "-artifacts.sha256")

    def create(self, manifest, payload=b"fixture"):
        prefix = manifest.parent.parent
        target = prefix / "lib/archive.a"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(payload)
        manifest.parent.mkdir(parents=True, exist_ok=True)
        manifest.write_text(hashlib.sha256(payload).hexdigest() + "  lib/archive.a\n")
        return hashlib.sha256(manifest.read_bytes()).hexdigest()

    def test_liblzma_relocation_preserves_both_profile_identities(self):
        family = "ps4-kit-liblzma"
        revision, name = RELOCATIONS[family]
        for mode in ("debug", "release"):
            with self.subTest(mode=mode):
                relative = f"{family}/{revision}/{mode}/share/{name}-artifacts.sha256"
                active = self.root / family / "active" / mode / "share" / f"{name}-artifacts.sha256"
                expected = self.create(active, mode.encode())
                self.assertEqual(verify_manifest(self.root, relative, expected), active.parent.parent)
                with self.assertRaisesRegex(ValueError, "différent"):
                    resolve_manifest(self.root, relative, "a" * 64)

    def test_host_and_target_relocated_exactly(self):
        for family in sorted(HOST_RELOCATIONS):
            revision, name = RELOCATIONS[family]
            for mode in ("host", "debug", "release"):
                with self.subTest(family=family, mode=mode):
                    relative = f"{family}/{revision}/{mode}/share/{name}-artifacts.sha256"
                    active = self.root / family / "active" / mode / "share" / f"{name}-artifacts.sha256"
                    expected = self.create(active, f"{family}-{mode}".encode())
                    self.assertEqual(verify_manifest(self.root, relative, expected), active.parent.parent)
                    with self.assertRaisesRegex(ValueError, "différent"):
                        resolve_manifest(self.root, relative, "b" * 64)
                    with self.assertRaisesRegex(ValueError, "non attestée"):
                        resolve_manifest(self.root, relative.replace(revision, "b"*40), expected)

    def test_exact_historical_without_active(self):
        expected = self.create(self.old)
        self.assertEqual(verify_manifest(self.root, self.relative, expected),
                         self.old.parent.parent)

    def test_exact_relocated_with_visible_diagnostic(self):
        expected = self.create(self.active)
        out = io.StringIO()
        with contextlib.redirect_stderr(out):
            self.assertEqual(verify_manifest(self.root, self.relative, expected),
                             self.active.parent.parent)
        self.assertIn("Relocalisation attestée", out.getvalue())
        self.assertIn("active/debug", out.getvalue())

    def test_present_historical_different_no_fallback(self):
        expected = self.create(self.active)
        self.create(self.old, b"wrong")
        with self.assertRaisesRegex(ValueError, "différent"):
            resolve_manifest(self.root, self.relative, expected)

    def test_active_different_no_substitution(self):
        self.create(self.active, b"other release")
        with self.assertRaisesRegex(ValueError, "différent"):
            resolve_manifest(self.root, self.relative, "a" * 64)

    def test_missing_active_manifest(self):
        with self.assertRaisesRegex(ValueError, "absent"):
            resolve_manifest(self.root, self.relative, "a" * 64)

    def test_unregistered_source_or_profile_rejected(self):
        expected = self.create(self.active)
        for relative in (self.relative.replace(RELOCATIONS["ps4-kit-libdvdnav"][0], "b"*40),
                         self.relative.replace("/debug/", "/host/"),
                         self.relative.replace("dvdnav-artifacts", "other-artifacts")):
            with self.subTest(relative=relative), self.assertRaisesRegex(ValueError, "non attestée"):
                resolve_manifest(self.root, relative, expected)

    def test_redirected_active_rejected(self):
        expected = self.create(self.old)
        self.old.parent.parent.parent.rename(self.root / "other")
        self.active.parent.parent.parent.symlink_to(self.root / "other", target_is_directory=True)
        with self.assertRaisesRegex(ValueError, "redirigé"):
            resolve_manifest(self.root, self.relative, expected)

    def test_redirected_old_rejected_even_when_active_matches(self):
        expected = self.create(self.active)
        self.old.parent.parent.parent.symlink_to(self.active.parent.parent.parent, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, "redirigé"):
            resolve_manifest(self.root, self.relative, expected)

    def test_invalid_relative_rejected(self):
        for relative in ("/etc/passwd", "../any", self.relative.replace("/debug/", "/../"),
                         self.relative.replace("/debug/", "//debug/")):
            with self.subTest(relative=relative), self.assertRaises(ValueError):
                historical_path(self.root, relative)

    def test_matching_manifest_but_corrupt_member_rejected(self):
        expected = self.create(self.active)
        (self.active.parent.parent / "lib/archive.a").write_bytes(b"corrupt")
        with self.assertRaises(subprocess.CalledProcessError):
            verify_manifest(self.root, self.relative, expected)

    def test_explicit_common_root_relocation(self):
        for family, (revision, name) in COMMON_ROOT_RELOCATIONS.items():
            relative = f"{family}/{revision}/share/{name}-artifacts.sha256"
            active = self.root / family / "active/common/share" / (name+"-artifacts.sha256")
            expected = self.create(active)
            with contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(verify_manifest(self.root, relative, expected), active.parent.parent)
            with self.assertRaisesRegex(ValueError, "non attestée"):
                resolve_manifest(self.root, relative.replace(revision, "b"*40), expected)
            with self.assertRaisesRegex(ValueError, "non attestée"):
                resolve_manifest(self.root, relative.replace("/share/", "/debug/share/"), expected)

    def test_xiph_exact_historical_package_paths(self):
        revision="497fd748f4c8b6dfb1feda637c366ade3f2d1750"
        lock=json.loads((Path(__file__).with_name("avc-sdk-compatibility.json")).read_text())["additional_packages"]
        for mode in ("host","debug","release"):
            for name in ("ogg","opus","vorbis","opusfile","flac"):
                relative=f"ps4-kit-xiph/{revision}/{mode}/{name}/share/{name}-artifacts.sha256"
                self.assertIn(relative,lock)
                active=self.root/"ps4-kit-xiph"/"active"/mode/name/"share"/(name+"-artifacts.sha256")
                expected=self.create(active,relative.encode())
                self.assertEqual(verify_manifest(self.root,relative,expected),active.parent.parent)
                with self.assertRaisesRegex(ValueError,"non attestée"):
                    resolve_manifest(self.root,relative.replace(revision,"a"*40),expected)

    def test_tiff_host_only_relocation(self):
        for family,revision in (("ps4-kit-libtiff","dc96b6edea1780157951b825d38ee4662db416c7"),
                                ("ps4-kit-libtiff-rich","6f3d87d3f7cf513e438b38a8a0694af14d675c16")):
            relative=f"{family}/{revision}/host/share/libtiff-artifacts.sha256"
            active=self.root/family/"active/host/share/libtiff-artifacts.sha256"
            expected=self.create(active)
            self.assertIn(relative,json.loads((Path(__file__).with_name("avc-sdk-compatibility.json")).read_text())["additional_packages"])
            self.assertEqual(verify_manifest(self.root,relative,expected),active.parent.parent)
            for mode in ("debug","release"):
                with self.assertRaisesRegex(ValueError,"non attestée"):
                    resolve_manifest(self.root,relative.replace("/host/",f"/{mode}/"),expected)

    def test_lcms2_host_only_relocation(self):
        family="ps4-kit-lcms2"
        revision="a4df7d829029dbb1b37bea3e450c38004c24ecd5"
        relative=f"{family}/{revision}/host/share/lcms2-artifacts.sha256"
        active=self.root/family/"active/host/share/lcms2-artifacts.sha256"
        expected=self.create(active)
        lock=json.loads((Path(__file__).with_name("avc-sdk-compatibility.json")).read_text())["additional_packages"]
        self.assertEqual(lock[relative], "02799f32c075a75b0ea2564d7a0186ad212ba68e6cdd476e645e98a850fa4e13")
        self.assertEqual(verify_manifest(self.root,relative,expected),active.parent.parent)
        for mode in ("debug","release"):
            with self.assertRaisesRegex(ValueError,"non attestée"):
                resolve_manifest(self.root,relative.replace("/host/",f"/{mode}/"),expected)
        with self.assertRaisesRegex(ValueError,"différent"):
            resolve_manifest(self.root,relative,"a"*64)

    def test_explicit_mappings_correspond_to_exact_historical_lock(self):
        toolchain = Path(__file__).resolve().parent
        locks = json.loads((toolchain / "wchar-sdk-compatibility.json").read_text())["packages"]
        locks.update(json.loads((toolchain / "avc-sdk-compatibility.json").read_text())["additional_packages"])
        lz4 = json.loads((toolchain / "lz4-active-providers.json").read_text())["profiles"]
        locks.update({f"ps4-kit-lz4/9ba81d410a21a25667e5f489b7dcb53c92cf470d/{mode}/share/lz4-artifacts.sha256": digest
                      for mode, digest in lz4.items()})
        for family, (revision, name) in RELOCATIONS.items():
            modes = ("host", "debug", "release") if family in HOST_RELOCATIONS else ("debug", "release")
            for mode in modes:
                key = f"{family}/{revision}/{mode}/share/{name}-artifacts.sha256"
                self.assertIn(key, locks)
                self.assertEqual(relocated_path(self.root, key),
                                 self.root / family / "active" / mode / "share" / (name + "-artifacts.sha256"))
        for family, (revision, name) in COMMON_ROOT_RELOCATIONS.items():
            key = f"{family}/{revision}/share/{name}-artifacts.sha256"
            self.assertIn(key, locks)
            self.assertEqual(relocated_path(self.root,key),
                             self.root / family / "active/common/share" / (name + "-artifacts.sha256"))



if __name__ == "__main__":
    unittest.main()
