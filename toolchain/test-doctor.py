#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
import os
import shlex
import runpy
from pathlib import Path
import subprocess
import tempfile
import unittest
from types import SimpleNamespace

API = runpy.run_path(str(Path(__file__).with_name("doctor.py")))


class DoctorTests(unittest.TestCase):
    def setUp(self):
        self.outputs = {
            "clang-23": "clang version 23.1.8 (release)",
            "clang++-23": "clang version 23.1.8 (release)",
            "ld.lld-23": "LLD 23.1.8 (GNU)",
            "llvm-ar-23": "LLVM version 23.1.8",
            "llvm-ranlib-23": "LLVM version 23.1.8",
            "llvm-readelf-23": "LLVM version 23.1.8",
            "llvm-nm-23": "LLVM version 23.1.8",
            "llvm-objdump-23": "LLVM version 23.1.8",
            "python3": "Python 3.11.0", "cmake": "cmake version 3.24.0",
            "ninja": "1.12.1", "pkg-config": "2.3.0",
        }

    def check(self):
        entries = API["diagnose"]("23.1.8", lambda n: n if n in self.outputs else None,
                                 lambda n: self.outputs[n])
        return {entry["tool"]: entry["status"] for entry in entries}

    def test_versions(self):
        self.assertEqual(set(self.check().values()), {"ok"})
        self.outputs["clang-23"] = "clang version 23.1.80"
        self.outputs["ld.lld-23"] = "LLD 22.0.0"
        self.outputs["cmake"] = "cmake version 3.23.9"
        states = self.check()
        for name in ("clang-23", "ld.lld-23", "cmake"):
            self.assertEqual(states[name], "wrong_version")

    def test_missing_and_invalid(self):
        del self.outputs["llvm-ar-23"]
        self.outputs["llvm-ranlib-23"] = "invalid"
        self.outputs["clang++-23"] = "clang version 23.1.8-rc1"
        states = self.check()
        self.assertEqual(states["llvm-ar-23"], "missing")
        self.assertEqual(states["llvm-ranlib-23"], "unavailable")
        self.assertEqual(states["clang++-23"], "unavailable")

    def test_llvm_path_hint_without_implicit_activation(self):
        old_path = os.environ.get("PATH")
        with tempfile.TemporaryDirectory(prefix="kit workspace ") as tmp:
            root = Path(tmp).resolve()
            sdk = root / "ps4-kit"
            sdk.mkdir()
            candidate = root / "llvm-23.1.8/bin"
            names = {row[0] for row in API["llvm_requirements"]("23.1.8")}
            current = API["diagnose"]("23.1.8",
                lambda n: n if n not in names and n in self.outputs else None,
                lambda n: self.outputs[n])
            self.assertIsNone(API["llvm_path_hint"](sdk, "23.1.8", current))
            candidate.mkdir(parents=True)
            for name in names:
                path = candidate / name
                path.write_text("fixture, never executed")
                path.chmod(0o700)
            hint = API["llvm_path_hint"](sdk, "23.1.8", current,
                                        lambda p: self.outputs[Path(p).name])
            self.assertEqual(hint["status"], "verified")
            self.assertTrue(hint["ready_after_activation"])
            self.assertEqual(hint["activation"], "export PATH=" + shlex.quote(str(candidate)) + ':"$PATH"')
            self.assertEqual(os.environ.get("PATH"), old_path)
            incomplete = [{**entry, "status": "missing"} if entry["tool"] == "ninja" else entry
                          for entry in current]
            self.assertFalse(API["llvm_path_hint"](sdk, "23.1.8", incomplete,
                lambda p: self.outputs[Path(p).name])["ready_after_activation"])
            self.outputs["ld.lld-23"] = "LLD 22.1.2"
            wrong = API["llvm_path_hint"](sdk, "23.1.8", current,
                                          lambda p: self.outputs[Path(p).name])
            self.assertEqual(wrong["status"], "unavailable")
            self.assertIsNone(wrong["activation"])
            outside = root / "other"
            outside.write_text("not a tool")
            outside.chmod(0o700)
            missing = candidate / "clang-23"
            missing.unlink()
            result = API["llvm_path_hint"](sdk, "23.1.8", current)
            self.assertIsNone(result["activation"])
            missing.symlink_to(outside)
            result = API["llvm_path_hint"](sdk, "23.1.8", current)
            self.assertIn("redirigé", result["error"])
            self.assertIsNone(result["activation"])
            ready = [{**entry, "status": "ok"} for entry in current]
            self.assertIsNone(API["llvm_path_hint"](sdk, "23.1.8", ready))
            self.assertIsNone(API["llvm_path_hint"](None, "23.1.8", current))

    def test_read_only_disk_preflight(self):
        real=runpy.run_path(str(API["ROOT"]/"scripts/disk_guard.py"))
        gb=real["GB"]
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            destination=root/"not-created"
            temp=root
            calls=[]
            def volume(path):
                calls.append(path)
                return root,"windows-C"
            guard={"GB":gb,"volume":volume,"windows_free":lambda:300*gb,
                   "installed_guard":lambda:True,"check":real["check"]}
            probe=API["disk_preflight"]
            report=probe(destination,40,guard=guard,temporary=temp,
                         disk_usage=lambda _:SimpleNamespace(free=100*gb))
            self.assertEqual(report["status"],"capacity_ok")
            self.assertEqual(report["peak_bytes"],40*gb)
            self.assertEqual(report["margin_bytes"],5*gb)
            self.assertFalse(report["reservation"])
            self.assertFalse(destination.exists())
            self.assertEqual(calls,[destination,temp])
            self.assertEqual(report["host_free_bytes"],300*gb)

            guard["windows_free"]=lambda:150*gb
            report=probe(destination,60,guard=guard,temporary=temp,
                         disk_usage=lambda _:SimpleNamespace(free=100*gb))
            self.assertEqual(report["status"],"capacity_ok")
            self.assertIsNotNone(report["warning"])
            guard["windows_free"]=lambda:99*gb
            report=probe(destination,40,guard=guard,temporary=temp,
                         disk_usage=lambda _:SimpleNamespace(free=100*gb))
            self.assertEqual(report["status"],"refused")
            guard["windows_free"]=lambda:300*gb
            report=probe(destination,96,guard=guard,temporary=temp,
                         disk_usage=lambda _:SimpleNamespace(free=100*gb))
            self.assertEqual(report["status"],"refused")

            def unavailable():
                raise OSError("mesure impossible")
            guard["windows_free"]=unavailable
            report=probe(destination,40,guard=guard,temporary=temp,
                         disk_usage=lambda _:SimpleNamespace(free=100*gb))
            self.assertEqual(report["status"],"unknown")
            self.assertIsNone(report["host_free_bytes"])
            self.assertEqual(report["destination_free_bytes"],100*gb)
            self.assertFalse(report["reservation"])

            guard["volume"]=lambda p:(root,"other" if p==temp else "windows-C")
            report=probe(destination,40,guard=guard,temporary=temp,
                         disk_usage=lambda _:SimpleNamespace(free=100*gb))
            self.assertIn("volumes distincts",report["error"])
            self.assertEqual(report["status"],"unknown")

    def test_sdk_selection_is_consistent_and_explicit(self):
        resolve=API["doctor_sdk"]
        with tempfile.TemporaryDirectory() as tmp:
            home=Path(tmp).resolve()
            stable=home/"dev/toolchains/ps4-kit"
            self.assertIsNone(resolve(None,environ={},home=home))
            stable.mkdir(parents=True)
            self.assertEqual(resolve(None,environ={},home=home),stable)
            alternate=home/"other-sdk"
            self.assertEqual(resolve(None,environ={"PS4_KIT_SDK":str(alternate)},home=home),alternate)
            self.assertEqual(resolve(stable,environ={"PS4_KIT_SDK":str(alternate)},home=home),stable)
            self.assertIsNone(resolve(None,True,environ={"PS4_KIT_SDK":str(alternate)},home=home))
            with self.assertRaises(ValueError):
                resolve(stable,True,environ={},home=home)
            for invalid in ("", "relative"):
                with self.assertRaises(ValueError):
                    resolve(None,environ={"PS4_KIT_SDK":invalid},home=home)

    def test_disk_preflight_requires_both_options(self):
        for args in (["--peak-gb","0"],["--build-dir","/tmp"],["--peak-gb","5"]):
            result=subprocess.run([str(API["ROOT"]/"ps4-kit"),"doctor",*args],
                                  capture_output=True,text=True)
            self.assertEqual(result.returncode,2)
            self.assertIn("requis ensemble",result.stderr)

    def test_lock_and_bad_sdk(self):
        version, identity = API["required_llvm"](None)
        self.assertRegex(version, r"^[0-9]+[.][0-9]+[.][0-9]+$")
        self.assertIsNone(identity)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                API["required_llvm"](Path(tmp))
            result = subprocess.run([str(API["ROOT"] / "ps4-kit"), "doctor", tmp],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("Diagnostic impossible", result.stderr)

    def test_sdk_exact_version_and_integrity(self):
        verify = runpy.run_path(str(API["ROOT"] / "toolchain/verify-orbis-sdk.py"))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            version = root / "llvm-version.txt"
            version.write_text("22.1.2\n")
            manifest = root / "sdk-manifest.json"
            manifest.write_text(json.dumps({"schema_version": 2, "name": "PS4 Kit",
                                           "headers_lock_sha256": "a" * 64,
                                           "files": verify["inventory"](root)}))
            digest = hashlib.sha256(manifest.read_bytes()).hexdigest()
            self.assertEqual(API["required_llvm"](root), ("22.1.2", digest))
            version.write_text("23.1.8")
            with self.assertRaises(ValueError):
                API["required_llvm"](root)


if __name__ == "__main__":
    unittest.main()
