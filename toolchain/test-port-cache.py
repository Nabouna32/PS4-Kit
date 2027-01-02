#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
import hashlib
import json
import runpy
import subprocess
import tempfile
import unittest
from unittest.mock import patch

HERE=Path(__file__).resolve().parent
CACHE=runpy.run_path(str(HERE/"port-cache.py"))
EXCHANGE=runpy.run_path(str(HERE.parent/"scripts/promote-sdk.py"))["exchange"]


class CacheTests(unittest.TestCase):
    def test_build_reuse_invalidation_and_failure(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp).resolve()
            output=root/"candidate"
            calls=[]
            value=[1]
            def build(path):
                calls.append(value[0])
                path.mkdir()
                source=path/"test.c"
                source.write_text(f"int value(void) {{ return {value[0]}; }}\n")
                subprocess.run(["cc", "-c", str(source), "-o", str(path/"test.o")], check=True)
                source.unlink()
            def inventory(path):
                return {"test.o": hashlib.sha256((path/"test.o").read_bytes()).hexdigest()}
            refresh=lambda inputs, builder=build: CACHE["refresh"](output, inputs, builder, inventory, EXCHANGE)
            self.assertEqual(refresh({"input":1}), "REBUILT")
            original=inventory(output)
            self.assertEqual(refresh({"input":1}), "REUSED")
            self.assertEqual(calls, [1])
            value[0]=2
            self.assertEqual(refresh({"input":2}), "REBUILT")
            current=inventory(output)
            self.assertNotEqual(original,current)
            self.assertEqual(calls,[1,2])
            def fail(path):
                path.mkdir()
                raise RuntimeError("compile failed")
            with self.assertRaises(RuntimeError): refresh({"input":3},fail)
            self.assertEqual(inventory(output),current)
            self.assertEqual(refresh({"input":2}), "REUSED")
            value[0]=4
            with patch.object(Path, "replace", side_effect=OSError("receipt unavailable")):
                with self.assertRaises(OSError): refresh({"input":4})
            self.assertEqual(inventory(output),current)
            self.assertEqual(refresh({"input":2}), "REUSED")
            output.rename(root/"active")
            self.assertEqual(refresh({"input":2}), "REUSED_ACTIVE")
            value[0]=3
            self.assertEqual(refresh({"input":3}), "REBUILT")
            self.assertEqual(inventory(root/"active"),current)
            self.assertEqual(calls,[1,2,4,3])
            (output/"test.o").write_bytes(b"corrupt")
            with self.assertRaisesRegex(ValueError,"modifié"): refresh({"input":4})
            self.assertEqual((output/"test.o").read_bytes(),b"corrupt")
    def test_ffmpeg_standard_recipe_commands(self):
        sdk=Path("/sdk");archive=Path("/source/ffmpeg.tar.xz");work=Path("/work/debug")
        spec=Path("/work/spec.json");fself=Path("/tools/create-fself")
        roots={k:"/kit/"+k for k in ("openssl", "dav1d", "bzip2", "xz")}
        build,test=CACHE["ffmpeg_commands"](sdk,archive,"debug",roots,work,spec,fself)
        self.assertEqual(build[2:], ["debug","lgpl3","/sdk","/source/ffmpeg.tar.xz",
                                   "/kit/openssl","/kit/dav1d","/kit/bzip2","/kit/xz","/work/debug","/work/spec.json"])
        self.assertEqual(test[2:], ["debug","lgpl3","/sdk","/work/debug/prefix",
                                   "/kit/openssl","/kit/dav1d","/kit/bzip2","/kit/xz","/tools/create-fself","","/work/spec.json"])
        with tempfile.TemporaryDirectory() as temp:
            sdk=Path(temp).resolve();(sdk/"sdk-manifest.json").write_text("unqualified")
            with self.assertRaisesRegex(ValueError,"Fichier absent"):
                CACHE["key"]("ffmpeg-rich",sdk,sdk/"archive")

    def test_curl_standard_recipe_commands(self):
        sdk=Path("/toolchains/ps4-kit");archive=Path("/source/curl.tar.xz")
        work=Path("/work/release");fself=Path("/tools/create-fself")
        roots=CACHE["curl_roots"](sdk,"release")
        self.assertEqual(list(roots),["openssl","zstd","brotli","nghttp2","tls"])
        dependencies=list(roots.values())
        self.assertTrue(all(path.endswith("/active/release") for path in dependencies))
        build,test=CACHE["curl_commands"](sdk,archive,"release",roots,work,fself)
        self.assertEqual(build[2:],["release",str(sdk),str(archive),*dependencies,str(work)])
        self.assertEqual(test[2:],["release",str(sdk),str(work/"prefix"),*dependencies,str(fself)])
        with tempfile.TemporaryDirectory() as temp:
            sdk=Path(temp).resolve();(sdk/"sdk-manifest.json").write_text("unqualified")
            with self.assertRaisesRegex(ValueError,"Fichier absent"):
                CACHE["key"]("libcurl-8-22",sdk,sdk/"archive")

    def test_curl_source_check_does_not_read_the_ffmpeg_lock(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            (root / "toolchain").mkdir()
            sdk = root / "sdk"
            sdk.mkdir()
            (sdk / "sdk-manifest.json").write_text("fixture")
            archive = root / "untrusted-curl.tar.xz"
            archive.write_bytes(b"not the pinned source")
            with patch.dict(CACHE["key"].__globals__, ROOT=root):
                # Sans aucun verrou FFmpeg, cURL vérifie toujours ses propres
                # octets et refuse une archive différente avant la compilation.
                with self.assertRaisesRegex(ValueError, "Archive source différente"):
                    CACHE["key"]("libcurl-8-22", sdk, archive)
                with self.assertRaisesRegex(FileNotFoundError, "ffmpeg-rich-target.lock.json"):
                    CACHE["key"]("ffmpeg-rich", sdk, archive)
                with self.assertRaisesRegex(FileNotFoundError, "libmodplug.lock.json"):
                    CACHE["key"]("libmodplug", sdk, archive)

    def test_fingerprint_uses_only_readonly_inventory(self):
        with tempfile.TemporaryDirectory() as temp:
            candidate = Path(temp).resolve() / "candidate"
            for mode in ("debug", "release"):
                prefix = candidate / mode
                (prefix / "lib").mkdir(parents=True)
                (prefix / "share").mkdir()
                archive = prefix / "lib/libmodplug.a"
                archive.write_bytes(mode.encode())
                manifest = prefix / "share/libmodplug-artifacts.sha256"
                manifest.write_text(hashlib.sha256(archive.read_bytes()).hexdigest()
                                    + "  ./lib/libmodplug.a\n")
            with patch.object(runpy, "run_path", wraps=runpy.run_path) as loader:
                result = CACHE["fingerprint"]("libmodplug", candidate)
            self.assertEqual(len(result), 2)
            self.assertEqual([Path(call.args[0]).name for call in loader.call_args_list],
                             ["provider-inventory.py"])
            (candidate / "debug/lib/libmodplug.a").write_bytes(b"modified")
            with self.assertRaisesRegex(ValueError, "Artefact modifié"):
                CACHE["fingerprint"]("libmodplug", candidate)

    def test_unmanaged_candidate_preserved(self):
        with tempfile.TemporaryDirectory() as temp:
            output=Path(temp).resolve()/"candidate"
            output.mkdir();(output/"keep").write_text("untouched")
            with self.assertRaisesRegex(ValueError,"non géré"):
                CACHE["refresh"](output,{},lambda p:self.fail("unexpected build"),lambda p:{},EXCHANGE)
            self.assertEqual((output/"keep").read_text(),"untouched")


    def test_compare_compilation_inputs_not_sdk_identity(self):
        old = {"sdk": "a", "source": "s", "recipe": {"build": "1", "port-cache.py": "old"},
               "dependencies": {"debug": {"zlib": "a", "openssl": "x"}}}
        new = {"sdk": "b", "source": "s", "recipe": {"build": "1", "port-cache.py": "new"},
               "dependencies": {"debug": {"zlib": "b", "openssl": "x"}}}
        self.assertEqual(CACHE["compile_inputs"](old), CACHE["compile_inputs"](new))
        new["dependencies"]["debug"]["openssl"] = "new"
        self.assertNotEqual(CACHE["compile_inputs"](old), CACHE["compile_inputs"](new))
        new["dependencies"]["debug"]["openssl"] = "x"
        new["recipe"]["build"] = "2"
        self.assertNotEqual(CACHE["compile_inputs"](old), CACHE["compile_inputs"](new))

    def test_exact_dispatch_choice_addition_does_not_invalidate_existing_port(self):
        old = {"sdk": "a", "source": "s", "recipe": {
            "port-qualify.py": "bdd97a1c6fbe065af144649bff0e9c9d1c851b398c0a45618c813b43efa7ee8e",
            "build-libcurl.sh": "unchanged"}}
        new = dict(old, sdk="b", recipe=dict(old["recipe"]))
        new["recipe"]["port-qualify.py"] = "21f6dc211fb761b0b7c705d2dcda27ad464ba4cc84f256f5cb8f68ecdab94778"
        self.assertEqual(CACHE["compile_inputs"](old), CACHE["compile_inputs"](new))
        new["recipe"]["port-qualify.py"] = "future-unknown-change"
        self.assertNotEqual(CACHE["compile_inputs"](old), CACHE["compile_inputs"](new))
        new["recipe"]["port-qualify.py"] = "21f6dc211fb761b0b7c705d2dcda27ad464ba4cc84f256f5cb8f68ecdab94778"
        new["recipe"]["build-libcurl.sh"] = "changed"
        self.assertNotEqual(CACHE["compile_inputs"](old), CACHE["compile_inputs"](new))

    def test_validated_receipt_reused_after_sdk_transition(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            output = root / "candidate"
            builds = []
            def build(path):
                builds.append(path)
                path.mkdir()
                (path / "lib.a").write_bytes(b"archive")
            def inventory(path):
                return {"lib.a": hashlib.sha256((path/"lib.a").read_bytes()).hexdigest()}
            def compatible(before, after, prefix):
                self.assertEqual(inventory(prefix), {"lib.a": hashlib.sha256(b"archive").hexdigest()})
                return before["recipe"] == after["recipe"]
            old = {"sdk": "a", "recipe": "same"}
            new = {"sdk": "b", "recipe": "same"}
            self.assertEqual(CACHE["refresh"](output, old, build, inventory, EXCHANGE), "REBUILT")
            self.assertEqual(CACHE["refresh"](output, new, build, inventory, EXCHANGE, compatible), "REUSED")
            output.rename(root/"active")
            self.assertEqual(CACHE["refresh"](output, new, build, inventory, EXCHANGE, compatible), "REUSED_ACTIVE")
            self.assertEqual(len(builds), 1)
            (root/"active/lib.a").write_bytes(b"corrupt")
            with self.assertRaises(ValueError):
                CACHE["refresh"](output, new, build, inventory, EXCHANGE, compatible)
            self.assertEqual(len(builds), 1)


    def test_retained_rollback_allows_verified_active_reuse(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            candidate = root/"candidate"
            active = root/"active"
            candidate.mkdir(); active.mkdir()
            (candidate/"lib.a").write_bytes(b"old")
            (active/"lib.a").write_bytes(b"new")
            def inventory(path):
                return {"lib.a": hashlib.sha256((path/"lib.a").read_bytes()).hexdigest()}
            saved = {"inputs": {"sdk": "a", "source": "s"}, "artifacts": inventory(active),
                     "identity": CACHE["identity"](active)}
            (root/".port-cache.json").write_text(json.dumps(saved))
            transition = {"active": inventory(active), "active_inode": active.stat().st_ino}
            compatible = lambda old, new, _: old["source"] == new["source"]
            reuse = lambda inputs: CACHE["reuse_retained_active"](candidate, inputs, transition,
                                                                 inventory, compatible)
            self.assertEqual(reuse({"sdk": "b", "source": "s"}), "REUSED_ACTIVE")
            with self.assertRaisesRegex(ValueError, "réellement modifiées"):
                reuse({"sdk": "b", "source": "different"})
            self.assertEqual((candidate/"lib.a").read_bytes(), b"old")
            (active/"lib.a").write_bytes(b"corrupt")
            with self.assertRaisesRegex(ValueError, "actif modifié"):
                reuse({"sdk": "b", "source": "s"})

if __name__ == "__main__": unittest.main()
