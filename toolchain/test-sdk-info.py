#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

API = runpy.run_path(str(Path(__file__).with_name("sdk-info.py")))


class SelectionTests(unittest.TestCase):
    def test_explicit_environment_and_default(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp).resolve()
            select = API["selected_sdk"]
            env = {"PS4_KIT_SDK": str(home / "custom")}
            self.assertEqual(select(home / "explicit", env, home), home / "explicit")
            self.assertEqual(select(None, env, home), home / "custom")
            self.assertEqual(select(None, {}, home), home / "dev/toolchains/ps4-kit")
            for value in ("", "relative/path"):
                with self.assertRaisesRegex(ValueError, "absolu"):
                    select(None, {"PS4_KIT_SDK": value}, home)
            # Une racine explicitement choisie mais absente n'est jamais remplacée.
            with self.assertRaisesRegex(ValueError, "absente"):
                API["inspect"](select(None, env, home))


class InfoTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.config = self.root / API["CONFIG"]
        for name, value in {
            API["CONFIG"]: "add_library(PS4Kit::Example INTERFACE IMPORTED)\n",
            "include/ps4-kit/example.h": "/* test */",
            "include/ps4-kit/private/example.h": "/* internal */",
            "lib/libexample.a": "archive",
            "lib/debug/libextra.a": "debug",
            "lib/libSceExample.so": "module",
            "lib/pkgconfig/example.pc": "Version: 1.0",
        }.items():
            f = self.root / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text(value)
        self.manifest = self.root / "sdk-manifest.json"
        value = {"schema_version": 2, "name": "PS4 Kit", "kit_commit": "a"*40,
                 "headers_lock_sha256": "b"*64,
                 "files": API["VERIFY"]["inventory"](self.root)}
        self.manifest.write_text(json.dumps(value))
        self.digest = hashlib.sha256(self.manifest.read_bytes()).hexdigest()

    def avc_fixture(self):
        kit=Path(__file__).resolve().parents[1]
        component=runpy.run_path(str(kit/"components/avc-gpl/package.py"))
        api=runpy.run_path(str(kit/"scripts/promote-provider.py"))
        active=self.root/"avc-gpl/active"
        package=active/"common"
        component["package"](package)
        return active,package,api

    def reseal_avc(self, package):
        marker=package/"share/avc-gpl-artifacts.sha256"
        marker.write_text("".join(
            f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(package).as_posix()}\n"
            for path in sorted(package.rglob("*")) if path.is_file() and path!=marker))

    def test_avc_gpl_existing_exact_legacy_layout(self):
        active,package,api=self.avc_fixture()
        specs,inventory=API["provider_inventory"](active,"avc-gpl",api)
        name="common/share/avc-gpl-artifacts.sha256"
        self.assertEqual(len(inventory),11)
        self.assertEqual(specs,{name:hashlib.sha256((active/name).read_bytes()).hexdigest()})
        # Keep the generic common-promotion rule strict.
        with self.assertRaisesRegex(ValueError,"Profil header-only absent"):
            api["verified_inventory"](active,specs)

    def test_avc_gpl_resealed_pc_is_refused(self):
        active,package,api=self.avc_fixture()
        pc=package/"lib/pkgconfig/ps4-kit-avc-gpl.pc"
        pc.write_text(pc.read_text().replace("Libs:", "Libs: -lunknown"))
        self.reseal_avc(package)
        with self.assertRaisesRegex(ValueError,"sources attestées"):
            API["provider_inventory"](active,"avc-gpl",api)

    def test_avc_gpl_resealed_binary_or_executable_refused(self):
        active,package,api=self.avc_fixture()
        extra=package/"lib/libunexpected.a"
        extra.write_bytes(b"!<arch>\n")
        self.reseal_avc(package)
        with self.assertRaisesRegex(ValueError,"sources attestées"):
            API["provider_inventory"](active,"avc-gpl",api)
        extra.unlink()
        self.reseal_avc(package)
        header=package/"include/ps4-kit-avc-gpl/OrbisAnnexB.h"
        header.chmod(0o755)
        with self.assertRaisesRegex(ValueError,"exécutable"):
            API["provider_inventory"](active,"avc-gpl",api)

    def test_curl_receipt_binds_active_artifacts_and_origin(self):
        qualification=API["QUALIFICATION"]
        active=self.root/"active"
        api={"identity":lambda path:[3,7],"fingerprint":lambda family,path:{"debug/share/curl-artifacts.sha256":"a"*64}}
        state={"identity":[3,7],"artifacts":{"debug/share/curl-artifacts.sha256":"a"*64},"inputs":{"sdk":"b"*64}}
        self.assertEqual(qualification["curl_receipt_state"](api,active,state),"b"*64)
        with self.assertRaisesRegex(ValueError,"Reçu"):
            qualification["curl_receipt_state"](api,active,dict(state,identity=[3,8]))
        with self.assertRaisesRegex(ValueError,"Reçu"):
            qualification["curl_receipt_state"](api,active,dict(state,artifacts={}))
        with self.assertRaisesRegex(ValueError,"historique"):
            qualification["curl_receipt_state"](api,active,dict(state,inputs={"sdk":"unknown"}))

    def test_data_provider_contracts(self):
        qualification=API["QUALIFICATION"]
        recipes=Path(__file__).parent
        for mode in ("debug","release"):
            for family in ("sqlite","libjpeg-turbo"):
                with self.subTest(mode=mode,family=family):
                    prefix=self.root/"providers"/family/mode
                    def put(name,data):
                        f=prefix/name
                        f.parent.mkdir(parents=True,exist_ok=True)
                        f.write_bytes(data if isinstance(data,bytes) else data.encode())
                    def seal():
                        marker=prefix/"share"/f"{family}-artifacts.sha256"
                        marker.write_text("".join(
                            f"{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.relative_to(prefix).as_posix()}\n"
                            for f in sorted(prefix.rglob("*")) if f.is_file() and f!=marker))
                    put(f"share/{family}-profile",mode+"\n")
                    if family=="sqlite":
                        version="3.55.0"
                        put("share/sqlite-source.sha256",
                            "# https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip\n"
                            "# SHA3-256 officiel : d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214\n"
                            "c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782  sqlite-amalgamation-3550000.zip\n")
                        put("share/sqlite-vfs-contract","orbis-vfs-identity-v1\n")
                        put("share/sqlite-3.55.0-orbis-vfs.patch",(recipes/"sqlite-3.55.0-orbis-vfs.patch").read_bytes())
                        for name in ("include/sqlite3.h","include/sqlite3ext.h","lib/libsqlite3.a",
                                     "lib/cmake/SQLite3/SQLite3Config.cmake","lib/cmake/SQLite3/SQLite3ConfigVersion.cmake",
                                     "lib/cmake/SQLite3/SQLite3Targets.cmake",f"lib/cmake/SQLite3/SQLite3Targets-{mode}.cmake"):
                            put(name,"fixture")
                        put("lib/pkgconfig/sqlite3.pc","Version: 3.55.0\n")
                        changed="share/sqlite-vfs-contract"
                        wrong="incorrect\n"
                    else:
                        version="3.2.2"
                        put("share/libjpeg-turbo.lock.json",(recipes/"libjpeg-turbo.lock.json").read_bytes())
                        put("share/libjpeg-turbo-build-contract",
                            "libjpeg-turbo 3.2.2 static PIC v6b API/ABI, TurboJPEG and NASM x86_64 runtime dispatch, arithmetic/8/12/16 sample support; private namespaced libspng, exact external zlib1.4, no CLI.\n")
                        put("share/libjpeg-turbo-zlib.identity","verified zlib\n")
                        put("lib/cmake/libjpeg-turbo/libjpeg-turboConfig.cmake",(recipes/"libjpeg-turboConfig.cmake").read_bytes())
                        for name in ("include/jpeglib.h","include/turbojpeg.h","lib/libjpeg.a","lib/libturbojpeg.a",
                                     "lib/cmake/libjpeg-turbo/libjpeg-turboConfigVersion.cmake"):
                            put(name,"fixture")
                        for pc in ("libjpeg","libturbojpeg"):
                            put(f"lib/pkgconfig/{pc}.pc","Version: 3.2.2\n")
                        changed="share/libjpeg-turbo-zlib.identity"
                        wrong="other zlib\n"
                    seal()
                    with patch.object(qualification["subprocess"],"check_output",return_value=b"verified zlib\n"):
                        result=qualification["data_consumer"](self.root,mode,family,prefix)
                        self.assertEqual(result["version"],version)
                        self.assertNotIn("build_sdk_manifest_sha256",result)
                        if family=="libjpeg-turbo":
                            self.assertEqual(result["cmake_args"],[
                                f"-DLIBJPEG_TURBO_ZLIB_LIBRARY={self.root}/lib/libz.a",
                                f"-DLIBJPEG_TURBO_ZLIB_HEADER_DIR={self.root}/include"])
                        original=(prefix/changed).read_bytes()
                        put(changed,wrong)
                        with self.assertRaisesRegex(ValueError,"Artefact modifié"):
                            qualification["data_consumer"](self.root,mode,family,prefix)
                        seal()
                        with self.assertRaisesRegex(ValueError,"différent"):
                            qualification["data_consumer"](self.root,mode,family,prefix)
                        put(changed,original)
                        put(f"share/{family}-profile","host\n")
                        seal()
                        with self.assertRaisesRegex(ValueError,"Profil"):
                            qualification["data_consumer"](self.root,mode,family,prefix)
                        put(f"share/{family}-profile",mode+"\n")
                        artifact=prefix/("lib/libsqlite3.a" if family=="sqlite" else "lib/libjpeg.a")
                        artifact.unlink()
                        seal()
                        with self.assertRaisesRegex(ValueError,"incomplète"):
                            qualification["data_consumer"](self.root,mode,family,prefix)

    def test_inventory(self):
        info = API["inspect"](self.root, expected_manifest=self.digest,
                              expected_commit="a"*40)
        self.assertEqual(info["file_count"], 7)
        self.assertEqual(info["manifest_schema_version"], 2)
        self.assertEqual(info["headers_lock_sha256"], "b"*64)
        self.assertIsNone(info["native_proof_sha256"])
        self.assertEqual(info["manifest_sha256"], self.digest)
        self.assertEqual(info["pkg_config_files"], {"example": str(self.root / "lib/pkgconfig/example.pc")})
        expected = sum(p.stat().st_size for p in self.root.rglob("*")
                       if p.is_file() and p != self.manifest)
        self.assertEqual(info["file_bytes"], expected)
        self.assertEqual(info["manifest_bytes"], self.manifest.stat().st_size)
        self.assertEqual(info["logical_bytes"], expected + self.manifest.stat().st_size)
        self.assertEqual(info["cmake_targets_declared"], ["PS4Kit::Example"])
        self.assertEqual(info["public_headers"], ["include/ps4-kit/example.h"])
        self.assertEqual(info["private_headers"], ["include/ps4-kit/private/example.h"])
        self.assertEqual(info["link_modules"], ["lib/libSceExample.so"])
        self.assertEqual(info["static_archives"], ["lib/debug/libextra.a", "lib/libexample.a"])
        self.assertEqual(info["target_execution"], "NOT_PERFORMED")

    def test_additive_identity_uses_verified_inventory(self):
        old=json.loads(self.manifest.read_text())
        old_raw=(json.dumps(old,indent=2)+"\n").encode()
        before=hashlib.sha256(old_raw).hexdigest()
        header=self.root/"include/ps4-kit/new_api.h"
        header.write_text("/* added */")
        new=dict(old,kit_commit="c"*40,files=API["VERIFY"]["inventory"](self.root))
        new_raw=(json.dumps(new,indent=2)+"\n").encode()
        after=hashlib.sha256(new_raw).hexdigest()
        self.manifest.write_bytes(new_raw)
        with tempfile.TemporaryDirectory() as tmp:
            recipe=Path(tmp).resolve()/"recipe.json"
            recipe.write_text(json.dumps({"schema_version":1,"rules":[{"schema_version":1,
                "reference":{"commit":old["kit_commit"],"manifest_sha256":before},
                "added":{"include/ps4-kit/new_api.h":new["files"]["include/ps4-kit/new_api.h"]},
                "unchanged_files":len(old["files"])}]}))
            identify=API["provider_identity"]
            self.assertEqual(identify(self.root,after,before,recipe),"additive")
            self.assertEqual(identify(self.root,after,"f"*64,recipe),"differs")
            header.write_text("tampered")
            with self.assertRaises(ValueError):
                identify(self.root,after,before,recipe)

    def test_additive_rule_not_applicable_to_later_sdk(self):
        old=json.loads(self.manifest.read_text())
        old_raw=(json.dumps(old,indent=2)+"\n").encode()
        before=hashlib.sha256(old_raw).hexdigest()
        header=self.root/"include/ps4-kit/new_api.h"
        header.write_text("/* added */")
        new=dict(old,kit_commit="d"*40,files=API["VERIFY"]["inventory"](self.root))
        with tempfile.TemporaryDirectory() as tmp:
            recipe=Path(tmp).resolve()/"recipe.json"
            recipe.write_text(json.dumps({"schema_version":1,"rules":[{"schema_version":1,
                "reference":{"commit":old["kit_commit"],"manifest_sha256":before},
                "added":{"include/ps4-kit/new_api.h":new["files"]["include/ps4-kit/new_api.h"]},
                "unchanged_files":len(old["files"])}]}))
            # New independent header: keep the old rule but require a new
            # compatibility proof. A change to an old header does likewise.
            extra=self.root/"include/ps4-kit/another_api.h"
            extra.write_text("/* later */")
            def identify():
                new["files"]=API["VERIFY"]["inventory"](self.root)
                data=(json.dumps(new,indent=2)+"\n").encode()
                self.manifest.write_bytes(data)
                return API["provider_identity"](self.root,hashlib.sha256(data).hexdigest(),before,recipe)
            self.assertEqual(identify(),"differs")
            extra.unlink()
            (self.root/"include/ps4-kit/example.h").write_text("/* changed */")
            self.assertEqual(identify(),"differs")

    def test_identity_session_reuses_only_verified_origins_and_rechecks_files(self):
        old = json.loads(self.manifest.read_text())
        old_raw = (json.dumps(old, indent=2)+"\n").encode()
        before = hashlib.sha256(old_raw).hexdigest()
        header = self.root/"include/ps4-kit/new_api.h"
        header.write_text("/* added */")
        new = dict(old, kit_commit="c"*40, files=API["VERIFY"]["inventory"](self.root))
        new_raw = (json.dumps(new, indent=2)+"\n").encode()
        after = hashlib.sha256(new_raw).hexdigest()
        self.manifest.write_bytes(new_raw)
        with tempfile.TemporaryDirectory() as tmp:
            recipe = Path(tmp).resolve()/"recipe.json"
            recipe.write_text(json.dumps({"schema_version":1,"rules":[{"schema_version":1,
                "reference":{"commit":old["kit_commit"],"manifest_sha256":before},
                "added":{"include/ps4-kit/new_api.h":new["files"]["include/ps4-kit/new_api.h"]},
                "unchanged_files":len(old["files"])}]}))
            contract = recipe.read_bytes()
            create = lambda: API["ProviderIdentitySession"](self.root, after, recipe)
            session = create()
            verify = Mock(wraps=API["VERIFY"]["verify"])
            with patch.dict(API["VERIFY"], {"verify": verify}):
                with patch.object(session, "check_identity", wraps=session.check_identity) as check:
                    self.assertEqual(session(before), "additive")
                    self.assertEqual(verify.call_count, 1)
                    self.assertEqual(session(before), "additive")
                    self.assertEqual(verify.call_count, 1)
                    self.assertEqual(session(after), "matches")
                    self.assertEqual(session("f"*64), "differs")
                    self.assertNotIn("f"*64, session.verified)
                    self.assertEqual(session(None), "not_recorded")
                    self.assertTrue(session.reused)
                    self.assertEqual(session.verified, {before})
                    session.finish()
                    self.assertEqual(verify.call_count, 2)
                    self.assertGreaterEqual(check.call_count, 4)
            # Une seconde consultation ne récupère aucune preuve précédente.
            session = create()
            self.assertFalse(session.verified)
            self.assertEqual(session(before), "additive")
            self.manifest.write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "Identité SDK modifiée"):
                session(before)
            self.manifest.write_bytes(new_raw)
            recipe.write_bytes(contract+b" ")
            with self.assertRaisesRegex(ValueError, "Catalogue SDK modifié"):
                session(before)
            recipe.write_bytes(contract)
            # La mutation physique ne modifie pas le manifeste : la relecture
            # finale est indispensable avant de restituer un résultat.
            self.assertEqual(session(before), "additive")
            header.write_text("tampered")
            with self.assertRaises(ValueError):
                session.finish()

    def test_report_declared_native_proof_without_inventing_one(self):
        manifest = json.loads(self.manifest.read_text())
        manifest["native_proof_sha256"] = "c"*64
        self.manifest.write_text(json.dumps(manifest))
        digest = hashlib.sha256(self.manifest.read_bytes()).hexdigest()
        info = API["inspect"](self.root, expected_manifest=digest)
        self.assertEqual(info["native_proof_sha256"], "c"*64)
        self.assertEqual(info["manifest_sha256"], digest)
        self.assertEqual(info["kit_commit"], "a"*40)
        self.assertEqual(info["headers_lock_sha256"], "b"*64)

    def test_manifest_and_commit_mismatch(self):
        for keyword in ({"expected_manifest": "0"*64}, {"expected_commit": "0"*40}):
            with self.assertRaises(ValueError):
                API["inspect"](self.root, **keyword)

    def test_invalid_export(self):
        self.config.write_text("invalid")
        with self.assertRaises(ValueError):
            API["inspect"](self.root)

    def test_extra_file(self):
        (self.root / "unexpected").write_text("extra")
        with self.assertRaises(ValueError):
            API["inspect"](self.root)

    def test_symlink(self):
        (self.root / "redirect").symlink_to(self.config)
        with self.assertRaises(ValueError):
            API["inspect"](self.root)

    def test_optional_provider(self):
        # Le répertoire extérieur du test isole le SDK et les fournisseurs frères.
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            sdk.mkdir()
            active = base / "ps4-kit-example/active/debug"
            (active / "share").mkdir(parents=True)
            (active / "lib").mkdir()
            (active / "lib/libexample.a").write_text("archive")
            (active / "share/example.lock.json").write_text('{"version":"1.0"}')
            (active / "share/sdk-manifest.sha256").write_text("1"*64+"\n")
            cmake = active / "lib/cmake/example/ExampleConfig.cmake"
            cmake.parent.mkdir(parents=True)
            cmake.write_text("not executed")
            (cmake.parent / "ExampleConfigVersion.cmake").write_text("not executed")
            pc = active / "lib/pkgconfig/example.pc"
            pc.parent.mkdir()
            pc.write_text("Version: 1.0\n")
            manifest = active / "share/example-artifacts.sha256"
            manifest.write_text("".join(
                f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(active)}\n"
                for p in sorted(active.rglob("*")) if p.is_file()))
            info = API["inspect_provider"](sdk, "example", "1"*64)
            self.assertEqual(info["packages"][0]["sdk_identity"], "matches")
            self.assertEqual(info["packages"][0]["version"], "1.0")
            self.assertEqual(info["packages"][0]["prefix"], str(active))
            expected = sum(p.stat().st_size for p in active.rglob("*") if p.is_file())
            self.assertEqual(info["logical_bytes"], expected)
            self.assertEqual(info["packages"][0]["logical_bytes"], expected)
            self.assertEqual(info["packages"][0]["cmake_config_files"], [str(cmake)])
            self.assertEqual(info["packages"][0]["pkg_config_files"], {"example": str(pc)})
            cmake.write_text("altered")
            with self.assertRaises(ValueError):
                API["inspect_provider"](sdk, "example", "1"*64)
            cmake.write_text("not executed")
            self.assertEqual(API["inspect_provider"](sdk, "example", "2"*64)["packages"][0]["sdk_identity"], "differs")
            (active / "lib/libexample.a").write_text("altered")
            with self.assertRaises(ValueError):
                API["inspect_provider"](sdk, "example", "1"*64)
            for family in ("other", "../example"):
                with self.assertRaises(ValueError):
                    API["inspect_provider"](sdk, family, "1"*64)

    def test_cmake_arguments_select_mode_and_common(self):
        def entry(name, profile, identity="matches"):
            folder = self.root/name/profile
            folder.mkdir(parents=True, exist_ok=True)
            config = folder/(name+"Config.cmake")
            config.write_text("not executed")
            return {"profile": profile, "name": name, "version": "1.0",
                    "sdk_identity": identity, "manifest_sha256": "a"*64,
                    "cmake_config_files": [str(config)]}
        debug = entry("Example", "debug")
        release = entry("Example", "release")
        common = entry("Header", "common", "not_recorded")
        providers = [{"family":"example","inventory_verified":True,"packages":[debug,release]},
                     {"family":"header","inventory_verified":True,"packages":[common]}]
        for mode, chosen in (("debug",debug),("release",release)):
            result = API["cmake_arguments"](providers, mode, self.digest)
            self.assertEqual(result["args"], [f"-DExample_DIR={Path(chosen['cmake_config_files'][0]).parent}",
                                               f"-DHeader_DIR={Path(common['cmake_config_files'][0]).parent}"])
            self.assertEqual(result["packages"][0]["profile"], mode)
        for identity in ("not_recorded","differs"):
            debug["sdk_identity"] = identity
            with self.assertRaisesRegex(ValueError,"Identité SDK"):
                API["cmake_arguments"](providers, "debug", self.digest)
        debug["sdk_identity"] = "additive"
        self.assertEqual(API["cmake_arguments"](providers,"debug",self.digest)["packages"][0]["sdk_identity"],"additive")
        debug["sdk_identity"] = "matches"
        common["cmake_config_files"] = debug["cmake_config_files"]
        with self.assertRaisesRegex(ValueError,"ambiguë"):
            API["cmake_arguments"](providers, "debug", self.digest)
        common["cmake_config_files"] = []
        with self.assertRaisesRegex(ValueError,"absente"):
            API["cmake_arguments"](providers, "debug", self.digest)
        with self.assertRaisesRegex(ValueError,"Profil cible"):
            API["cmake_arguments"]([{"family":"host","inventory_verified":True,
                "packages":[entry("host","host")]}],"debug",self.digest)
        with self.assertRaises(ValueError):
            API["cmake_arguments"]([], "debug", self.digest)
        debug_path = Path(debug["cmake_config_files"][0])
        debug_path.unlink()
        debug_path.symlink_to(Path(release["cmake_config_files"][0]))
        with self.assertRaisesRegex(ValueError,"redirigée"):
            API["cmake_arguments"](providers[:1], "debug", self.digest)

    def test_qualified_closure_arguments_and_refusal(self):
        folder=self.root/"tiff"
        folder.mkdir()
        config=folder/"tiff-config.cmake"
        config.write_text("not executed")
        webp=self.root/"libwebp.pc"
        webp.write_text("Version: 1.6.0")
        tiff=folder/"libtiff-4.pc"
        tiff.write_text("Version: 4.7.2")
        entry={"profile":"debug","name":"libtiff","version":"4.7.2",
               "sdk_identity":"differs","manifest_sha256":"a"*64,
               "cmake_config_files":[str(config)],"pkg_config_files":{"libtiff-4":str(tiff)}}
        proof={"state":"qualified","cmake_args":["-DTIFF_FEATURE_PROFILE=core"],
               "pkg_config_files":{"libwebp":str(webp)}}
        provider={"family":"libtiff","inventory_verified":True,"packages":[entry],
                  "consumer_qualification":{"debug":proof}}
        result=API["cmake_arguments"]([provider],"debug",self.digest)
        self.assertEqual(result["args"],["-DTIFF_FEATURE_PROFILE=core",f"-DTIFF_DIR={folder}"])
        info={"manifest_sha256":self.digest,"pkg_config_files":{"libwebp":str(webp)},
              "optional_providers":[provider]}
        pc=API["pkg_config_command"](info,"debug")
        self.assertEqual(pc["modules"],{"libwebp":str(webp),"libtiff-4":str(tiff)})
        self.assertEqual(len(pc["search_dirs"]),2)
        rich_folder=self.root/"rich"
        rich_folder.mkdir()
        rich_config=rich_folder/"tiff-config.cmake"
        rich_config.write_text("not executed")
        rich_pc=rich_folder/"libtiff-4.pc"
        rich_pc.write_text("Version: 4.7.2")
        rich_entry={**entry,"cmake_config_files":[str(rich_config)],
                    "pkg_config_files":{"libtiff-4":str(rich_pc)}}
        rich_proof={**proof,"cmake_args":["-DTIFF_FEATURE_PROFILE=rich"]}
        rich_provider={**provider,"family":"libtiff-rich","packages":[rich_entry],
                       "consumer_qualification":{"debug":rich_proof}}
        self.assertEqual(API["cmake_arguments"]([rich_provider],"debug",self.digest)["args"],
                         ["-DTIFF_FEATURE_PROFILE=rich",f"-DTIFF_DIR={rich_folder}"])
        with self.assertRaisesRegex(ValueError,"concurrent"):
            API["cmake_arguments"]([provider,rich_provider],"debug",self.digest)
        with self.assertRaisesRegex(ValueError,"ambigu"):
            API["pkg_config_command"]({**info,"optional_providers":[provider,rich_provider]},"debug")
        # Mere identical source SDK does not authorize an unqualified closure.
        entry["sdk_identity"]="matches"
        proof["state"]="refused"
        with self.assertRaisesRegex(ValueError,"Fermeture consommateur"):
            API["cmake_arguments"]([provider],"debug",self.digest)
        with self.assertRaisesRegex(ValueError,"Fermeture consommateur"):
            API["pkg_config_command"](info,"debug")

    def test_font_pair_only_final_config_selected(self):
        base=self.root/"pair"
        ft=base/"freetype/lib/cmake/freetype/freetype-config.cmake"
        final=base/"freetype/lib/cmake/harfbuzz/harfbuzz-config.cmake"
        bootstrap=base/"harfbuzz/lib/cmake/harfbuzz/harfbuzz-config.cmake"
        for path in (ft,final,bootstrap):
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text("not executed")
        entry={"profile":"debug","version":"2.15.0","sdk_identity":"not_recorded",
               "manifest_sha256":"a"*64}
        provider={"family":"freetype-rich","inventory_verified":True,
                  "packages":[{**entry,"name":"freetype","cmake_config_files":[str(ft),str(final)]},
                              {**entry,"name":"harfbuzz","cmake_config_files":[str(bootstrap)]}],
                  "consumer_qualification":{"debug":{"state":"qualified",
                      "cmake_args":["-DFREETYPE_FEATURE_PROFILE=rich-final"],
                      "cmake_config_selection":{"freetype":[str(ft),str(final)],"harfbuzz":[]}}}}
        args=API["cmake_arguments"]([provider],"debug",self.digest)["args"]
        self.assertEqual(args,["-DFREETYPE_FEATURE_PROFILE=rich-final",
                              f"-DFreetype_DIR={ft.parent}",f"-Dharfbuzz_DIR={final.parent}"])
        self.assertNotIn(str(bootstrap.parent)," ".join(args))
        provider["packages"][0]["cmake_config_files"].remove(str(final))
        with self.assertRaisesRegex(ValueError,"qualifiée différente"):
            API["cmake_arguments"]([provider],"debug",self.digest)

    def test_flatbuffers_versions_mutually_exclusive(self):
        providers=[]
        for family in ("flatbuffers","flatbuffers-piers"):
            folder=self.root/family
            folder.mkdir()
            config=folder/"flatbuffers-config.cmake"
            config.write_text("not executed")
            pc=folder/"flatbuffers.pc"
            pc.write_text("Version: 1")
            entry={"profile":"debug","name":"flatbuffers","version":"1",
                   "sdk_identity":"not_recorded","manifest_sha256":"a"*64,
                   "cmake_config_files":[str(config)],"pkg_config_files":{"flatbuffers":str(pc)}}
            proof={"state":"qualified","cmake_args":["-DFLATBUFFERS_HOST_ROOT="+str(folder/"host")],
                   "pkg_config_files":{}}
            provider={"family":family,"inventory_verified":True,"packages":[entry],
                      "consumer_qualification":{"debug":proof}}
            providers.append(provider)
            self.assertIn("-Dflatbuffers_DIR="+str(folder),
                          API["cmake_arguments"]([provider],"debug",self.digest)["args"])
        with self.assertRaisesRegex(ValueError,"concurrent"):
            API["cmake_arguments"](providers,"debug",self.digest)
        info={"manifest_sha256":self.digest,"pkg_config_files":{},"optional_providers":providers}
        with self.assertRaisesRegex(ValueError,"ambigu"):
            API["pkg_config_command"](info,"debug")

    def test_dependency_pc_only_from_verified_inventory(self):
        folder=self.root/"dependency/lib/pkgconfig"
        folder.mkdir(parents=True)
        pc=folder/"dependency.pc"
        pc.write_text("Version: 1")
        api=API["QUALIFICATION"]
        self.assertEqual(api["dependency_pc"]((folder.parent.parent,),[str(pc)]),
                         {"dependency":str(pc)})
        with self.assertRaisesRegex(ValueError,"non attestée"):
            api["dependency_pc"]((folder.parent.parent,),[])

    def test_pkg_config_command_isolated(self):
        def entry(name, profile, identity="matches", module=None):
            folder = self.root / f"{name} with spaces" / profile
            folder.mkdir(parents=True, exist_ok=True)
            module = module or name
            pc = folder / (module + ".pc")
            pc.write_text(f"Name: {module}\nDescription: fixture\nVersion: 1.0\n")
            return {"profile": profile, "name": name, "version": "1.0",
                    "sdk_identity": identity, "manifest_sha256": self.digest,
                    "pkg_config_files": {module: str(pc)}}
        def provider(name, *entries):
            return {"family": name, "inventory_verified": True, "packages": list(entries)}
        debug = entry("library", "debug")
        release = entry("library", "release")
        common = entry("headers", "common", "not_recorded")
        core = entry("core", "common")["pkg_config_files"]
        info = {"manifest_sha256": self.digest, "pkg_config_files": core,
                "optional_providers": [provider("lib", debug, release), provider("headers", common)]}
        for mode, package in (("debug", debug), ("release", release)):
            report = API["pkg_config_command"](info, mode)
            self.assertEqual(report["modules"], {**core, **package["pkg_config_files"], **common["pkg_config_files"]})
            self.assertEqual(report["args"][1], "-i")
            self.assertEqual(report["args"][2], "PKG_CONFIG_LIBDIR=" + ":".join(report["search_dirs"]))
            self.assertEqual(report["args"][-1], "--static")
            self.assertEqual([p["profile"] for p in report["packages"]], [mode, "common"])
            other = release if mode == "debug" else debug
            self.assertNotIn(str(Path(other["pkg_config_files"]["library"]).parent),
                             report["search_dirs"])
        bad = [
            provider("host", entry("host", "host")),
            provider("differs", entry("differs", "debug", "differs")),
            provider("unknown", entry("unknown", "debug", "not_recorded")),
            provider("missing", {**debug, "pkg_config_files": {}}),
            provider("duplicate", entry("duplicate", "debug", module="core")),
            provider("colon", entry("bad:path", "debug", module="bad")),
            provider("newline", entry("bad" + chr(10) + "path", "debug", module="bad")),
        ]
        for item in bad:
            with self.subTest(family=item["family"]), self.assertRaises(ValueError):
                API["pkg_config_command"]({**info, "optional_providers": [item]}, "debug")
        with self.assertRaises(ValueError):
            API["pkg_config_command"]({**info, "optional_providers": []}, "debug")
        pc = Path(debug["pkg_config_files"]["library"])
        pc.unlink()
        pc.symlink_to(Path(release["pkg_config_files"]["library"]))
        with self.assertRaisesRegex(ValueError, "redirigée"):
            API["pkg_config_command"](info, "debug")

    @staticmethod
    def package(base, name, profile):
        for relative, content in {"lib/libfixture.a": "archive",
                                  f"share/{name}-profile": profile,
                                  f"lib/cmake/{name}/{name}Config.cmake": "not executed"}.items():
            f = base / relative
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text(content)
        manifest = base / f"share/{name}-artifacts.sha256"
        manifest.write_text("".join(
            f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(base).as_posix()}\n"
            for p in sorted(base.rglob("*")) if p.is_file()))
        return hashlib.sha256(manifest.read_bytes()).hexdigest()

    def test_pair_inventory_and_tamper(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            sdk.mkdir()
            active = base / "ps4-kit-freetype-rich/active"
            for mode in ("debug", "release"):
                lines = []
                for name in ("freetype", "harfbuzz"):
                    digest = self.package(active / mode / name, name, mode)
                    lines.append(f"{digest}  {name}/share/{name}-artifacts.sha256")
                (active / mode / "pair.sha256").write_text("\n".join(lines)+"\n")
            info = API["inspect_provider"](sdk, "freetype-rich", self.digest)
            self.assertEqual(len(info["packages"]), 4)
            self.assertEqual({p["profile"] for p in info["packages"]}, {"debug", "release"})
            pair_bytes = sum((active / mode / "pair.sha256").stat().st_size
                             for mode in ("debug", "release"))
            self.assertEqual(info["logical_bytes"],
                             sum(p["logical_bytes"] for p in info["packages"]) + pair_bytes)
            for package in info["packages"]:
                prefix = active / package["profile"] / package["name"]
                self.assertEqual(package["prefix"], str(prefix))
                self.assertEqual(package["cmake_config_files"],
                                 [str(prefix / "lib/cmake" / package["name"] /
                                      (package["name"] + "Config.cmake"))])
            pair = active / "debug/pair.sha256"
            old = pair.read_text()
            pair.write_text(old.replace(old[:64], "0"*64))
            with self.assertRaisesRegex(ValueError, "Manifeste extérieur"):
                API["inspect_provider"](sdk, "freetype-rich", self.digest)
            pair.write_text(old)
            (active / "extra").write_text("extra")
            with self.assertRaisesRegex(ValueError, "Inventaire"):
                API["inspect_provider"](sdk, "freetype-rich", self.digest)

    def test_common_provider_inventory(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            sdk.mkdir()
            package = base / "ps4-kit-example/active/common"
            for rel, text in {"include/example.hpp":"// header",
                              "share/example-profile":"header-only\n",
                              "share/example.lock.json":'{"version":"1.0"}'}.items():
                f = package / rel
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_text(text)
            manifest = package / "share/example-artifacts.sha256"
            manifest.write_text("".join(
                f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(package).as_posix()}\n"
                for p in sorted(package.rglob("*")) if p.is_file()))
            shared_inventory = API["provider_inventory_api"]()
            report = API["inspect_provider"](sdk, "example", self.digest,
                                             inventory_api=shared_inventory)
            self.assertEqual(len(report["packages"]), 1)
            entry = report["packages"][0]
            self.assertEqual(entry["profile"], "common")
            self.assertEqual(entry["version"], "1.0")
            self.assertEqual(entry["sdk_identity"], "not_recorded")
            self.assertEqual(entry["logical_bytes"], report["logical_bytes"])
            (package / "include/example.hpp").write_text("// changed")
            with self.assertRaisesRegex(ValueError, "Artefact modifié"):
                API["inspect_provider"](sdk, "example", self.digest,
                                        inventory_api=shared_inventory)

    def test_multiple_families_load_inventory_functions_once(self):
        shared_inventory = {}
        load_api = Mock(return_value=shared_inventory)
        inspect_provider = Mock(side_effect=lambda sdk, family, identity, session, **kwargs: {"family": family})
        main = API["main"]
        with patch.dict(main.__globals__, selected_sdk=lambda value: self.root,
                        inspect=Mock(return_value={"manifest_sha256": self.digest}),
                        provider_inventory_api=load_api, inspect_provider=inspect_provider), \
                patch("sys.argv", ["sdk-info", "--provider", "one", "--provider", "two", "--json"]), \
                patch("builtins.print"):
            main()
        load_api.assert_called_once_with()
        self.assertEqual(inspect_provider.call_count, 2)
        for call in inspect_provider.call_args_list:
            self.assertIs(call.kwargs["inventory_api"], shared_inventory)

    def test_redirected_family_is_not_followed(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            shutil.copytree(self.root, sdk)
            other = base / "unrelated"
            other.mkdir()
            (base / "ps4-kit-redirect").symlink_to(other, target_is_directory=True)
            self.assertEqual(API["discover_provider_layouts"](sdk),
                             {"active": [], "without_active": [], "redirected": ["redirect"]})
            cmd = [sys.executable, "-B", str(Path(__file__).with_name("sdk-info.py")),
                   str(sdk), "--all-providers", "--json"]
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            report = json.loads(result.stdout)
            self.assertEqual(report["provider_errors"][0]["family"], "redirect")
            self.assertIsNone(report["active_logical_bytes"])
            self.assertEqual(report["provider_families_without_active"], [])
            # Une entrée active redirigée (même brisée) n'est pas hors inventaire.
            family = base / "ps4-kit-broken-active"
            family.mkdir()
            (family / "active").symlink_to(base / "missing", target_is_directory=True)
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            report = json.loads(result.stdout)
            self.assertEqual({e["family"] for e in report["provider_errors"]},
                             {"redirect", "broken-active"})
            self.assertEqual(report["provider_families_without_active"], [])

    def test_direct_host_and_discovery(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            shutil.copytree(self.root, sdk)
            active = base / "ps4-kit-openssl-host/active"
            self.package(active, "openssl", "host")
            (base / "ps4-kit-old/candidate").mkdir(parents=True)
            info = API["inspect_provider"](sdk, "openssl-host", self.digest)
            self.assertEqual(info["packages"][0]["profile"], "host")
            (base / "ps4-kit-not-a-directory").write_text("outside")
            self.assertEqual(API["discover_provider_layouts"](sdk),
                             {"active": ["openssl-host"], "without_active": ["old"], "redirected": []})
            cmd = [sys.executable, "-B", str(Path(__file__).with_name("sdk-info.py")),
                   str(sdk), "--all-providers", "--json"]
            good = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(good.returncode, 0, good.stderr)
            totals = json.loads(good.stdout)
            self.assertEqual(totals["provider_families_without_active"], ["old"])
            self.assertEqual(totals["active_logical_bytes"],
                             totals["logical_bytes"] + info["logical_bytes"])
            broken = base / "ps4-kit-broken/active"
            broken.mkdir(parents=True)
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            report = json.loads(result.stdout)
            self.assertEqual([x["family"] for x in report["optional_providers"]], ["openssl-host"])
            self.assertEqual([x["family"] for x in report["provider_errors"]], ["broken"])
            self.assertIsNone(report["active_logical_bytes"])
            (active / "share/openssl-profile").write_text("debug")
            with self.assertRaises(ValueError):
                API["inspect_provider"](sdk, "openssl-host", self.digest)

    def test_find_only_matching_local_families(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            shutil.copytree(self.root, sdk)
            self.package(base / "ps4-kit-example/active/debug", "example", "debug")
            (base / "ps4-kit-example-old/candidate").mkdir(parents=True)
            (base / "ps4-kit-unrelated/active").mkdir(parents=True)
            cmd = [sys.executable, "-B", str(Path(__file__).with_name("sdk-info.py")), str(sdk), "--json", "--find"]
            def search(name):
                result = subprocess.run(cmd + [name], capture_output=True, text=True)
                return result, json.loads(result.stdout)
            result, data = search("EXAMPLE")
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual([x["family"] for x in data["optional_providers"]], ["example"])
            self.assertEqual(data["provider_families_without_active"], ["example-old"])
            self.assertEqual(data["provider_errors"], [])
            self.assertNotIn("active_logical_bytes", data)
            result, data = search("absent")
            self.assertEqual(result.returncode, 0)
            self.assertEqual(data["optional_providers"], [])
            result, data = search("unrelated")
            self.assertEqual(result.returncode, 1)
            self.assertEqual(data["provider_errors"][0]["family"], "unrelated")
            (base / "ps4-kit-example-link").symlink_to(base / "external", target_is_directory=True)
            result, data = search("example")
            self.assertEqual(result.returncode, 1)
            self.assertEqual(data["provider_errors"][0]["family"], "example-link")
            result = subprocess.run(cmd + [""], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)

    def test_pkg_config_versions(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            sdk = base / "ps4-kit"
            sdk.mkdir()
            package = base / "ps4-kit-example/active/debug"
            self.package(package, "example", "debug")
            pc = package / "lib/pkgconfig"
            pc.mkdir()
            a, b = pc / "a.pc", pc / "b.pc"
            a.write_text("Version: 1.2.3\n")
            b.write_text("Version: 1.2.3\n")
            manifest = package / "share/example-artifacts.sha256"
            def regenerate():
                manifest.write_text("".join(
                    f"{hashlib.sha256(p.read_bytes()).hexdigest()}  ./{p.relative_to(package).as_posix()}\n"
                    for p in sorted(package.rglob("*")) if p.is_file() and p != manifest))
            def report():
                return API["inspect_provider"](sdk, "example", self.digest)["packages"][0]
            regenerate()
            self.assertEqual(report()["version"], "1.2.3")
            self.assertEqual(report()["version_source"], "pkg_config")
            b.write_text("Version: 2.0\n")
            regenerate()
            info = report()
            self.assertIsNone(info["version"])
            self.assertEqual(info["pkg_config_versions"], {"a": "1.2.3", "b": "2.0"})
            b.write_text("Version: ${release}\n")
            regenerate()
            self.assertIsNone(report()["pkg_config_versions"]["b"])
            a.write_text("Version: 9.9\n")
            with self.assertRaises(ValueError):
                report()
            regenerate()
            (package / "share/example.lock.json").write_text('{"version":"4.0"}')
            regenerate()
            self.assertEqual(report()["version"], "4.0")
            self.assertEqual(report()["version_source"], "lock")
            self.assertEqual(report()["pkg_config_versions"]["a"], "9.9")

    def test_noncanonical(self):
        with self.assertRaises(ValueError):
            API["inspect"](self.root / "lib" / "..")


if __name__ == "__main__":
    unittest.main()
