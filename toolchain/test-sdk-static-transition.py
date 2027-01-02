#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import io
import json
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("verify-sdk-static-transition.py")))


class StaticTransitionTests(unittest.TestCase):
    def manifest(self, files):
        values = {key: "unchanged" for key in API["ABI_KEYS"]}
        values["files"] = files
        return values

    def test_runtime_changes_only_do_not_require_source_rebuild(self):
        before = self.manifest({"lib/libc.a": {"sha256": "old"}})
        after = self.manifest({"lib/libc.a": {"sha256": "new"}})
        self.assertEqual(API["classify"](before, after), ([], ["lib/libc.a"], []))

    def test_link_wrap_policy_and_application_helper_are_runtime_inputs(self):
        before=self.manifest({"lib/kit-core.o":1,"link-wraps.txt":1,"cmake/application.cmake":1})
        after=self.manifest({"lib/kit-core.o":2,"link-wraps.txt":2,"cmake/application.cmake":2})
        self.assertEqual(API["classify"](before,after),
                         ([],["cmake/application.cmake","lib/kit-core.o","link-wraps.txt"],[]))

    def test_consumer_cmake_config_requires_non_consumption_proof(self):
        config = "lib/cmake/PS4Kit/PS4KitConfig.cmake"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            old, new = root/"old", root/"new"
            old.mkdir(); new.mkdir()
            for directory, value in ((old, "old"), (new, "new")):
                (directory/"sdk-manifest.json").write_text(json.dumps(self.manifest({config:value})))
            source = root/"provider.cmake"
            verify = lambda *args, **kwargs: None  # synthetic manifest fixtures
            self.assertEqual(API["classify"](self.manifest({config:1}),self.manifest({config:2})),
                             ([],[config],[]))
            with self.assertRaisesRegex(ValueError,"sans sources"):
                API["transition"](old,new,[],verify)
            for data in ("add_library(provider STATIC provider.c)",
                         '#include "ps4kit-fd.h"',
                         "find_package(PS4Kit CONFIG REQUIRED)",
                         "target_link_libraries(provider PRIVATE PS4Kit::Graphics)",
                         "include(PS4KitConfig.cmake)",
                         "include(ps4kit-config.cmake)",
                         "ps4_kit_link_mesa(provider)",
                         "set(PS4Kit_DIR /somewhere)",
                         "module: ps4kit:trust"):
                source.write_text(data)
                inputs=[(source,API["digest"](source))]
                if data.startswith(("add_library","#include","module:")):
                    result=API["transition"](old,new,inputs,verify)
                    self.assertEqual(result["state"],"relink_required")
                    self.assertEqual(result["runtime"],[config])
                    self.assertEqual(result["sources"][0]["files"],1)
                else:
                    with self.assertRaisesRegex(ValueError,"potentiellement consommé"):
                        API["transition"](old,new,inputs,verify)

    def test_local_imported_alias_is_not_sdk_dependency(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "provider-config.cmake"
            local = """add_library(Freetype::Freetype STATIC IMPORTED)
if(TARGET PS4Kit::FreeType AND NOT TARGET Freetype::Freetype)
  message(FATAL_ERROR "Cible concurrente")
endif()
if(NOT TARGET PS4Kit::FreeType)
  add_library(PS4Kit::FreeType ALIAS Freetype::Freetype)
endif()
"""
            source.write_text(local)
            API["inspect_sources"]([(source, API["digest"](source))], set(), cmake_package=True)
            for additional in ("find_package(PS4Kit CONFIG REQUIRED)",
                               "target_link_libraries(provider PRIVATE PS4Kit::Graphics)"):
                source.write_text(local + additional)
                with self.assertRaisesRegex(ValueError, "potentiellement consommé"):
                    API["inspect_sources"]([(source, API["digest"](source))], set(), cmake_package=True)
            for different in (local.replace("add_library(Freetype::Freetype STATIC IMPORTED)", ""),
                              local.replace('message(FATAL_ERROR "Cible concurrente")',
                                            'target_link_libraries(provider PRIVATE PS4Kit::FreeType)'),
                              local.replace("ALIAS Freetype::Freetype", "ALIAS PS4Kit::Graphics")):
                source.write_text(different)
                with self.assertRaisesRegex(ValueError, "potentiellement consommé"):
                    API["inspect_sources"]([(source, API["digest"](source))], set(), cmake_package=True)

    def test_provider_info_host_tool_does_not_invalidate_static_archive(self):
        common = {"lib/libc.a": 1}
        before = self.manifest(common)
        for path in ("bin/ps4-kit-provider-info", "bin/ps4-kit-medialibrary-bank"):
            after = self.manifest({**common, path: 1})
            self.assertEqual(API["classify"](before, after), ([], [], [path]))
            self.assertEqual(API["classify"](after, self.manifest({**common, path: 2})), ([], [], [path]))
        paths = ["bin/ps4-kit-medialibrary-bank", "bin/ps4-kit-provider-info"]
        self.assertEqual(API["classify"](before, self.manifest({**common, **dict.fromkeys(paths, 1)})),
                         ([], [], paths))
        # Never generalize the exception to a compiler or unknown executable.
        with self.assertRaisesRegex(ValueError, "non classée"):
            API["classify"](before, self.manifest({**common, "bin/unknown": 1}))

    def test_changed_compilation_driver_rejected(self):
        with self.assertRaisesRegex(ValueError, "non classée"):
            API["classify"](self.manifest({"bin/ps4-kit-cc": 1}),
                            self.manifest({"bin/ps4-kit-cc": 2}))

    def test_removed_header_and_abi_change_rejected(self):
        with self.assertRaisesRegex(ValueError, "retiré"):
            API["classify"](self.manifest({"include/foo.h": 1}), self.manifest({}))
        before, after = self.manifest({}), self.manifest({})
        after["headers_lock_sha256"] = "changed"
        with self.assertRaisesRegex(ValueError, "ABI"):
            API["classify"](before, after)

    def test_source_scan_rejects_used_header_and_transitive_include(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "include").mkdir()
            (root / "include/outer.h").write_text('#include "changed.h"\n')
            (root / "include/changed.h").write_text("int foo;")
            tokens = API["header_tokens"]((root,), ["include/changed.h"])
            self.assertIn(b"outer.h", tokens)
            archive = root / "source.tar"
            for data, accepted in [(b"int main(void) {return 0;}", True),
                                   (b'#include "outer.h"\n', False),
                                   (b'#if __has_include("changed.h")\n#endif', False)]:
                with tarfile.open(archive, "w") as tar:
                    entry = tarfile.TarInfo("src/a.c")
                    entry.size = len(data)
                    tar.addfile(entry, io.BytesIO(data))
                inputs = [(archive, hashlib.sha256(archive.read_bytes()).hexdigest())]
                if accepted:
                    self.assertEqual(API["inspect_sources"](inputs, tokens)[0]["files"], 1)
                else:
                    with self.assertRaisesRegex(ValueError, "potentiellement consommé"):
                        API["inspect_sources"](inputs, tokens)

    def test_namespaced_header_does_not_match_unrelated_libc_basename(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            namespace=root/"include/ps4-kit"
            namespace.mkdir(parents=True)
            (namespace/"memory.h").write_text("int foo;")
            (root/"include/memory.h").write_text("int unrelated;")
            (root/"include/ordinary.h").write_text('#include "memory.h"\n')
            (root/"include/version").write_text('#include <ordinary.h>\n')
            (namespace/"dependent.h").write_text('#include "memory.h"\n')
            (root/"include/actual.h").write_text('#include <ps4-kit/dependent.h>\n')
            tokens=API["header_tokens"]((root,),["include/ps4-kit/memory.h"])
            self.assertIn(b"ps4-kit/memory.h",tokens)
            self.assertIn(b"ps4-kit/dependent.h",tokens)
            self.assertIn(b"actual.h",tokens)
            self.assertNotIn(b"memory.h",tokens)
            self.assertNotIn(b"memory",tokens)
            self.assertNotIn(b"ordinary.h",tokens)
            self.assertNotIn(b"version",tokens)
            source=root/"source.c"
            for data,accepted in [
                (b'#include <memory.h>\n#include <memory>\n#define VERSION 1',True),
                (b'#include <ps4-kit/memory.h>',False),
                (b'#include <ps4-kit/dependent.h>',False),
                (b'#include "actual.h"',False),
                (b'if __has_include("ps4-kit/memory.h")',False),
                (b'CFLAGS+=-I/sdk/include/ps4-kit',False),
                (b'include_directories("/sdk/" "ps4-kit")',False),
                (b'#define MARIADB_PLUGINDIR "/ps4-kit/mariadb/lib//libmariadb3/plugin"',True),
                (b'#define KIT_HEADER(x) <ps4-kit/x.h>',False),
            ]:
                source.write_bytes(data)
                args=[(source,API["digest"](source))]
                if accepted:
                    self.assertEqual(API["inspect_sources"](args,tokens)[0]["files"],1)
                else:
                    with self.assertRaisesRegex(ValueError,"potentiellement consommé"):
                        API["inspect_sources"](args,tokens)

    def test_orbis_namespace_does_not_match_ffmpeg_np_member(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            namespace = root / "include/orbis"
            (namespace / "_types").mkdir(parents=True)
            (namespace / "_types/Np.h").write_text("int foo;")
            (namespace / "_types/relative.h").write_text('#include "Np.h"\n')
            (namespace / "NpManager.h").write_text('#include <orbis/_types/Np.h>\n')
            (root / "include/np.h").write_text("int unrelated;")
            (root / "include/ordinary.h").write_text('#include <np.h>\n')
            tokens = API["header_tokens"]((root,), ["include/orbis/_types/Np.h"])
            self.assertIn(b"orbis/_types/np.h", tokens)
            self.assertIn(b"orbis/_types/relative.h", tokens)
            self.assertIn(b"orbis/npmanager.h", tokens)
            self.assertIn(b"include/orbis", tokens)
            self.assertNotIn(b"np", tokens)
            self.assertNotIn(b"np.h", tokens)
            self.assertNotIn(b"ordinary.h", tokens)
            source = root / "libxeve.c"
            for data, accepted in (
                (b'imgb->np = 3; for(i=0; i<imgb->np; ++i) {}', True),
                (b'#include <np.h>', True),
                (b'#include <orbis/_types/Np.h>', False),
                (b'#include <orbis/NpManager.h>', False),
                (b'#include <orbis/_types/relative.h>', False),
                (b'if __has_include("orbis/_types/Np.h")', False),
                (b'CFLAGS+=-I/sdk/include/orbis/_types', False),
                (b'CFLAGS+=-iquote orbis/_types', False),
                (b'include_directories("/sdk/" "orbis")', False),
                (b'#define HEADER(x) <orbis/_types/x.h>', False),
            ):
                source.write_bytes(data)
                args = [(source, API["digest"](source))]
                if accepted:
                    self.assertEqual(API["inspect_sources"](args, tokens)[0]["files"], 1)
                else:
                    with self.assertRaisesRegex(ValueError, "potentiellement consommé"):
                        API["inspect_sources"](args, tokens)

    def test_markdown_repository_link_is_not_a_compiler_input(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive=Path(tmp)/"source.tar"
            for name,data,accepted in [
                ("README.md",b"    [JPEGenc](https://github.com/osamu620/JPEGenc),\n",True),
                ("README.md",b"#include <JpegEnc.h>\n",False),
                ("README.md",b"[JpegEnc.h](https://github.com/osamu620/JPEGenc)\n",False),
                ("src/example.c",b"[JPEGenc](https://github.com/osamu620/JPEGenc),\n",False),
            ]:
                data=data.replace(b"\n",b"\n")
                with tarfile.open(archive,"w") as tar:
                    entry=tarfile.TarInfo(name);entry.size=len(data);tar.addfile(entry,io.BytesIO(data))
                inputs=[(archive,hashlib.sha256(archive.read_bytes()).hexdigest())]
                if accepted:
                    self.assertEqual(API["inspect_sources"](inputs,{b"jpegenc",b"jpegenc.h"})[0]["files"],1)
                else:
                    with self.assertRaisesRegex(ValueError,"potentiellement consommé"):
                        API["inspect_sources"](inputs,{b"jpegenc",b"jpegenc.h"})

    def test_source_digest_is_checked(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "archive.tar"
            path.write_bytes(b"not an archive")
            with self.assertRaisesRegex(ValueError, "différente"):
                API["inspect_sources"]([(path, "0" * 64)], {b"foo.h"})

    def test_snapshot_contains_only_verified_manifest(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)/"sdk"
            root.mkdir()
            raw = b'{"name":"PS4 Kit","files":{}}'
            (root/"sdk-manifest.json").write_bytes(raw)
            seen = []
            snapshot = API["snapshot_verified_manifest"](root,
                lambda sdk, **kw: seen.append(kw["expect_manifest_sha256"]), Path(tmp)/"cache")
            self.assertEqual(snapshot.read_bytes(), raw)
            self.assertEqual(seen, [hashlib.sha256(raw).hexdigest()])
            self.assertEqual(list(snapshot.parent.iterdir()), [snapshot])

    def test_pinned_codeload_archive_name(self):
        commit = "e1930a2f23607ae1af0ed2362bcc9e49293e2fc7"
        lock = {"url": "https://codeload.github.com/Konstanty/libmodplug/tar.gz/" + commit,
                "commit": commit}
        self.assertEqual(API["locked_archive_name"](lock), "libmodplug-e1930a2.tar.gz")
        with self.assertRaisesRegex(ValueError, "Commit Codeload différent"):
            API["locked_archive_name"](dict(lock, commit="0"*40))
        self.assertEqual(API["locked_archive_name"]({"url":"https://example.org/a.tar.xz"}),"a.tar.xz")

    def test_manifest_attested_source_field(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            provider=root/"prefix"; share=provider/"share"; share.mkdir(parents=True)
            archives=root/"archives"; archives.mkdir()
            archive=archives/"fixture.tar.xz"
            archive.write_bytes(b"synthetic archive witness")
            digest=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
            lock=share/"libzip.lock.json"
            lock.write_text(json.dumps({"source":"https://example.test/fixture.tar.xz","sha256":digest(archive)}))
            manifest=share/"libzip-artifacts.sha256"
            manifest.write_text(f"{digest(lock)}  ./share/libzip.lock.json\n")
            self.assertEqual(API["provider_sources"](provider,"share/libzip-artifacts.sha256",digest(manifest),[archives]),
                             [(archive,digest(archive))])
            archive.write_bytes(b"tampered")
            with self.assertRaisesRegex(ValueError,"Archive de construction vérifiée absente"):
                API["provider_sources"](provider,"share/libzip-artifacts.sha256",digest(manifest),[archives])

    def test_nested_matroska_and_mbedtls_sources_are_digest_bound(self):
        for nested in ("source","sources"):
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp); provider=root/"provider"; share=provider/"share"; share.mkdir(parents=True)
                archives=root/"archives";archives.mkdir()
                names=["a.tar.xz","b.tar.xz"] if nested=="sources" else ["a.tar.xz"]
                records={}
                for name in names:
                    archive=archives/name;archive.write_bytes(name.encode())
                    records[name]={"url":"https://example.test/"+name,"sha256":hashlib.sha256(archive.read_bytes()).hexdigest()}
                lock=share/"nested.lock.json"
                lock.write_text(json.dumps({nested:records if nested=="sources" else records[names[0]]}))
                manifest=share/"nested-artifacts.sha256"
                digest=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
                manifest.write_text(f"{digest(lock)}  ./share/nested.lock.json\n")
                got=API["provider_sources"](provider,"share/nested-artifacts.sha256",digest(manifest),[archives])
                self.assertEqual(got,[(archives/name,digest(archives/name)) for name in names])
                (archives/names[-1]).write_bytes(b"tampered")
                with self.assertRaises(ValueError):
                    API["provider_sources"](provider,"share/nested-artifacts.sha256",digest(manifest),[archives])

    def test_local_aliases_are_digest_bound(self):
        for upstream,local,family in (
            ("brotli-db24a98.tar.gz","brotli-1.2.1.tar.gz","freetype-rich"),
            ("libconfig-a211339.tar.gz","libconfig-1.8.3-a211339.tar.gz","libconfig"),
            ("QR-Code-generator-720f62b.tar.gz","qrcodegen-720f62b.tar.gz","qrcodegen"),
            ("xxHash-c87183a.tar.gz","xxHash-c87183a77d67f7d37e3d2d1b7eaac5e7c695e4f0.tar.gz","xxhash"),
        ):
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp); provider=root/("ps4-kit-"+family)/"active"/"debug"
                share=provider/"share";share.mkdir(parents=True)
                archives=root/"archives";archives.mkdir()
                archive=archives/local;archive.write_bytes(b"exact source")
                unrelated=archives/upstream;unrelated.write_bytes(b"wrong digest")
                checksum=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
                lock=share/"source-source.sha256";lock.write_text(checksum(archive)+"  "+upstream+"\n")
                manifest=share/"source-artifacts.sha256"
                manifest.write_text(checksum(lock)+"  ./share/source-source.sha256\n")
                self.assertEqual(API["provider_sources"](provider,"share/source-artifacts.sha256",checksum(manifest),[archives]),
                                 [(archive,checksum(archive))])
                archive.write_bytes(b"tampered")
                with self.assertRaises(ValueError):
                    API["provider_sources"](provider,"share/source-artifacts.sha256",checksum(manifest),[archives])

    def test_attested_local_egl_and_prepared_sdl2_sources(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);provider=root/"provider";share=provider/"share";share.mkdir(parents=True)
            repository=root/"repo";source=repository/"gpu/orbis-egl-compat/compat.c"
            source.parent.mkdir(parents=True);source.write_text("int foo;")
            h=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
            egl=share/"orbis-egl-compat-source.sha256"
            egl.write_text(h(source)+"  https://github.com/Nabouna32/PS4-Kit\n")
            self.assertEqual(API["local_prepared_sources"](provider,{"share/"+egl.name:h(egl)},repository),
                             [(source,h(source))])
            source.write_text("changed")
            with self.assertRaises(ValueError):
                API["local_prepared_sources"](provider,{"share/"+egl.name:h(egl)},repository)
            prepared=repository/"build/sdl2-orbis-qualification/source";prepared.mkdir(parents=True)
            cfile=prepared/"sdl.c";cfile.write_text("int ok;")
            identity="f"*64
            receipt=share/"sdl2-prepared.json"
            receipt.write_text(json.dumps({"source_inventory_sha256":identity,"files":{"sdl.c":h(cfile)}}))
            (prepared/"ps4-kit-sdl2-prepared.json").write_bytes(receipt.read_bytes())
            lock=share/"sdl2.lock.json";lock.write_text(json.dumps({"source_inventory_sha256":identity}))
            build=share/"sdl2-build.json"
            build.write_text(json.dumps({"source_inventory_sha256":identity,
                                         "source_lock_sha256":h(lock),"prepared_receipt_sha256":h(receipt)}))
            files={"share/"+q.name:h(q) for q in (receipt,lock,build)}
            sources=API["local_prepared_sources"](provider,files,repository)
            self.assertEqual(sources,[(cfile,h(cfile))])
            self.assertEqual(API["inspect_sources"](sources,{b"foo.h"})[0]["files"],1)
            cfile.write_text("modified")
            with self.assertRaises(ValueError):
                API["local_prepared_sources"](provider,files,repository)

    def test_gitiles_archive_name_checks_commit(self):
        commit="3cd1e08fbb06dba5658f0d69a56eddbaddcbf627"
        data={"url":"https://chromium.googlesource.com/libyuv/libyuv/+archive/"+commit+".tar.gz","commit":commit}
        self.assertEqual(API["locked_archive_name"](data),"libyuv-3cd1e08.tar.gz")
        data["commit"]="0"*40
        with self.assertRaises(ValueError):
            API["locked_archive_name"](data)

    def test_codeload_eight_character_archive_is_digest_bound(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve()
            provider=root/"prefix"; share=provider/"share"; share.mkdir(parents=True)
            archives=root/"archives"; archives.mkdir()
            archive=archives/"sample-12345678.tar.gz"
            archive.write_bytes(b"synthetic archive witness")
            digest=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
            lock=share/"sample.lock.json"
            commit="12345678"+"a"*32
            lock.write_text(json.dumps({"url":"https://codeload.github.com/example/sample/tar.gz/"+commit,
                                        "commit":commit,"sha256":digest(archive)}))
            manifest=share/"sample-artifacts.sha256"
            manifest.write_text(f"{digest(lock)}  ./share/sample.lock.json\n")
            self.assertEqual(API["provider_sources"](provider,"share/sample-artifacts.sha256",digest(manifest),[archives]),
                             [(archive,digest(archive))])
            archive.write_bytes(b"tampered")
            with self.assertRaisesRegex(ValueError,"Archive de construction vérifiée absente"):
                API["provider_sources"](provider,"share/sample-artifacts.sha256",digest(manifest),[archives])

    def test_sha512_source_digest(self):
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp)/"source"
            file.write_bytes(b"source")
            self.assertEqual(API["digest"](file,"sha512"),hashlib.sha512(b"source").hexdigest())


if __name__ == "__main__":
    unittest.main()
