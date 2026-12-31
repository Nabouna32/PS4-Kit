#!/usr/bin/env python3
"""Tests sur deux fichiers synthétiques, sans archive ni PRX tiers."""
import hashlib
import io
import json
import os
import shutil
import subprocess
import xml.etree.ElementTree as ET
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest

SCRIPTS = Path(__file__).resolve().parent
API = runpy.run_path(str(SCRIPTS / "stage-app-runtime.py"))
CHECK = runpy.run_path(str(SCRIPTS / "app_runtime.py"))


class RuntimeTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.stage = self.root / "stage"
        self.stage.mkdir()
        self.archive = self.root / "test.tar"
        self.lock = {"members": {}}
        with tarfile.open(self.archive, "w") as archive:
            for name in ("libc.prx", "libSceFios2.prx"):
                data = ("test-" + name).encode()
                path = "fixture/" + name
                info = tarfile.TarInfo(path)
                info.size = len(data)
                archive.addfile(info, io.BytesIO(data))
                self.lock["members"][name] = {
                    "archive_path": path, "sha256": hashlib.sha256(data).hexdigest(),
                    "bytes": len(data)}
        self.lock["archive_sha256"] = API["digest"](self.archive)

    def test_missing_and_complete(self):
        with self.assertRaises(ValueError):
            API["check"](self.stage, self.lock)
        expected = API["install"](self.stage, self.archive, self.lock)
        self.assertEqual(API["check"](self.stage, self.lock), expected)
        self.assertEqual(API["install"](self.stage, self.archive, self.lock), expected)
        (self.stage / "sce_module/libSceFios2.prx").unlink()
        with self.assertRaisesRegex(ValueError, "libSceFios2"):
            API["check"](self.stage, self.lock)

    def test_hash_and_no_overwrite(self):
        self.lock["archive_sha256"] = "0"*64
        with self.assertRaisesRegex(ValueError, "Archive"):
            API["install"](self.stage, self.archive, self.lock)
        self.lock["archive_sha256"] = API["digest"](self.archive)
        (self.stage / "sce_module").mkdir()
        file = self.stage / "sce_module/libc.prx"
        file.write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "écraser"):
            API["install"](self.stage, self.archive, self.lock)
        self.assertEqual(file.read_bytes(), b"other")
        self.assertFalse((self.stage / "sce_module/libSceFios2.prx").exists())

    def test_symlink(self):
        (self.stage / "sce_module").symlink_to(self.root, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, "sce_module"):
            API["install"](self.stage, self.archive, self.lock)


    def manifest(self, file, *, omit=False, duplicate=False, redirect=False):
        root=ET.Element("volume")
        files=ET.SubElement(root,"files")
        for name in self.lock["members"]:
            if omit and name=="libSceFios2.prx":
                continue
            target="sce_module/"+name
            source="./"+target
            if redirect and name=="libSceFios2.prx":
                source="./sce_module/libc.prx"
            ET.SubElement(files,"file",targ_path=target,orig_path=source)
            if duplicate and name=="libSceFios2.prx":
                ET.SubElement(files,"file",targ_path="./"+target,orig_path=source)
        ET.ElementTree(root).write(file,encoding="utf-8")

    def test_manifest_required_entries_and_sources(self):
        expected=API["install"](self.stage,self.archive,self.lock)
        gp4=self.stage/"pkg.gp4"
        self.manifest(gp4)
        self.assertEqual(CHECK["check_manifest"](self.stage,gp4,self.lock),expected)
        for options,msg in (({"omit":True},"manquantes"),
                            ({"duplicate":True},"ambiguë"),({"redirect":True},"différente")):
            with self.subTest(options=options):
                self.manifest(gp4,**options)
                with self.assertRaisesRegex(ValueError,msg):
                    CHECK["check_manifest"](self.stage,gp4,self.lock)
        self.manifest(gp4)
        (self.stage/"sce_module/libSceFios2.prx").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError,"libSceFios2"):
            CHECK["check_manifest"](self.stage,gp4,self.lock)

    def test_missing_member_in_lock_fails(self):
        self.lock["members"].pop("libc.prx")
        with self.assertRaisesRegex(ValueError,"Verrou incomplet"):
            CHECK["check"](self.stage,self.lock)

    def prepare_packager_fixture(self):
        # Reproduce the actual common script with a synthetic lock. The
        # instrumented builder always refuses to generate a package.
        tools=self.root/"scripts"
        tools.mkdir()
        for name in ("make-pkg.sh","app_runtime.py","gp4-fix-dirs.py"):
            shutil.copyfile(SCRIPTS/name,tools/name)
        (tools/"app-runtime.lock.json").write_text(json.dumps(self.lock))
        oo=self.root/"resources"
        (oo/"samples/piglet/sce_module").mkdir(parents=True)
        (oo/"bin/linux").mkdir(parents=True)
        marker=self.root/"pkgtool-calls"
        stub=oo/"bin/linux/PkgTool.Core"
        stub.write_text("""#!/bin/bash
printf '%s\n' "$1" >> "$PKGTOOL_MARKER"
if [[ $1 == pkg_build ]]; then
  exit 73
fi
""")
        stub.chmod(0o755)
        gp4=oo/"bin/linux/create-gp4"
        gp4.write_text("""#!/usr/bin/env python3
import os, xml.etree.ElementTree as ET
root=ET.Element("volume")
files=ET.SubElement(root,"files")
ET.SubElement(root,"rootdir")
mode=os.environ.get("TEST_GP4","complete")
for name in ("libc.prx","libSceFios2.prx"):
    target="sce_module/"+name
    if mode=="omit" and name=="libSceFios2.prx":
        continue
    source="./"+target
    if mode=="redirect" and name=="libSceFios2.prx":
        source="./sce_module/libc.prx"
    ET.SubElement(files,"file",targ_path=target,orig_path=source)
ET.ElementTree(root).write("pkg.gp4",encoding="utf-8")
""")
        gp4.chmod(0o755)
        (self.stage/"sce_sys").mkdir()
        (self.stage/"sce_sys/icon0.png").write_bytes(b"icon fixture")
        (self.stage/"sce_sys/param.sfo").write_bytes(b"sfo fixture")
        (self.stage/"eboot.bin").write_bytes(b"not an executable")
        env=dict(os.environ,OPENORBIS=str(oo),PKGTOOL=str(stub),
                 PKGTOOL_MARKER=str(marker),NO_RIGHT_SPRX="1")
        command=["bash",str(tools/"make-pkg.sh"),str(self.stage),"TEST00001",
                 "fixture","01.00","FIXTURE",str(self.root/"out")]
        return command,env,marker

    def test_packager_refuses_missing_modules_all_styles_before_pkgtool(self):
        command,env,marker=self.prepare_packager_fixture()
        for style in ("plain","retroarch","keep"):
            with self.subTest(style=style):
                result=subprocess.run(command,env=dict(env,SFO_STYLE=style),
                                      capture_output=True,text=True)
                self.assertNotEqual(result.returncode,0)
                self.assertIn("Contrôle runtime refusé",result.stderr)
                self.assertIn("libc.prx",result.stderr)
                self.assertFalse(marker.exists())

    def test_packager_reaches_stub_only_with_exact_manifest(self):
        command,env,marker=self.prepare_packager_fixture()
        API["install"](self.stage,self.archive,self.lock)
        for mode in ("omit","redirect","complete"):
            with self.subTest(mode=mode):
                if marker.exists():
                    marker.unlink()
                result=subprocess.run(command,env=dict(env,TEST_GP4=mode),
                                      capture_output=True,text=True)
                self.assertTrue(marker.exists())
                calls=marker.read_text().splitlines()
                if mode=="complete":
                    self.assertEqual(result.returncode,73)
                    self.assertIn("pkg_build",calls)
                else:
                    self.assertNotEqual(result.returncode,0)
                    self.assertNotIn("pkg_build",calls)
                    self.assertIn("Contrôle runtime refusé",result.stderr)

    def test_relocated_checker_has_no_install_action(self):
        API["install"](self.stage,self.archive,self.lock)
        export=self.root/"export/bin"
        export.mkdir(parents=True)
        checker=export/"ps4-kit-package-check"
        shutil.copyfile(SCRIPTS/"app_runtime.py",checker)
        (export/"app-runtime.lock.json").write_text(json.dumps(self.lock))
        result=subprocess.run(["python3","-B",checker,"--stage",self.stage],capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual(json.loads(result.stdout),CHECK["check"](self.stage,self.lock))
        result=subprocess.run(["python3","-B",checker,"--stage",self.stage,"--archive",self.archive],
                              capture_output=True,text=True)
        self.assertNotEqual(result.returncode,0)


if __name__ == "__main__":
    unittest.main()
