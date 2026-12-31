#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest

API = runpy.run_path(str(Path(__file__).with_name("qualify-sdl2-provider.py")))


class ProviderTests(unittest.TestCase):
    def test_package_manifest_is_complete(self):
        with tempfile.TemporaryDirectory() as temp:
            source=Path(temp)
            include=source/"include"
            include.mkdir()
            for name in ("SDL_config_orbis.h","SDL_version.h"):
                (include/name).write_text("synthetic\n")
            files=API["package_files"]("debug",source,b"!<arch>\n",{"LICENSE.txt":b"notice"},{"version":"2.32.10"})
            manifest=files.pop(Path("share/sdl2-artifacts.sha256")).decode()
            self.assertEqual(manifest, "".join(hashlib.sha256(data).hexdigest()+"  "+str(name)+"\n"
                                               for name,data in sorted(files.items())))
            pc=files[Path("lib/pkgconfig/sdl2.pc")].decode()
            self.assertIn("Libs: ${libdir}/libSDL2.a",pc)
            self.assertNotIn("-lSDL2",pc)
            self.assertIn("Requires.private: ps4kit-graphics",pc)
            with self.assertRaises(ValueError):
                API["package_files"]("debug",source,b"bad",{},{})

    def test_cmake_profile_and_provider_selection(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            sdk=root/"sdk"
            config=sdk/"lib/cmake/PS4Kit"
            config.mkdir(parents=True)
            (sdk/"include").mkdir()
            (config/"PS4KitConfig.cmake").write_text(
                'add_library(PS4Kit::Graphics INTERFACE IMPORTED)\n'
                'set_property(TARGET PS4Kit::Graphics PROPERTY INTERFACE_INCLUDE_DIRECTORIES "${PS4_KIT_ROOT}/include")\n')
            prefix=root/"relocated"
            for name,data in API["metadata"]("debug").items():
                p=prefix/name
                p.parent.mkdir(parents=True,exist_ok=True)
                p.write_bytes(data)
            archive=b"!<arch>\n"
            (prefix/"lib/libSDL2.a").write_bytes(archive)
            (prefix/"share").mkdir()
            (prefix/"share/sdl2-artifacts.sha256").write_text(hashlib.sha256(archive).hexdigest()+"  lib/libSDL2.a\n")
            (prefix/"include/SDL2").mkdir(parents=True)
            project=root/"project"
            project.mkdir()
            (project/"CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.24)\nproject(check NONE)\n'
                'if(CONFLICT)\nadd_library(SDL2::SDL2-static STATIC IMPORTED)\n'
                'set_property(TARGET SDL2::SDL2-static PROPERTY IMPORTED_LOCATION /wrong.a)\nendif()\n'
                'find_package(SDL2 ${REQUESTED} CONFIG REQUIRED PATHS "${PREFIX}/lib/cmake/SDL2" NO_DEFAULT_PATH)\n'
                'get_target_property(found SDL2::SDL2-static IMPORTED_LOCATION)\n'
                'if(NOT found STREQUAL "${PREFIX}/lib/libSDL2.a")\nmessage(FATAL_ERROR "wrong archive")\nendif()\n'
                'find_package(SDL2 2.32.10 EXACT CONFIG REQUIRED PATHS "${PREFIX}/lib/cmake/SDL2" NO_DEFAULT_PATH)\n'
                'include("' + str(Path(__file__).with_name("PS4KitSDL2.cmake")) + '")\n'
                'set(SDL2_PREFIX "${PREFIX}")\n'
                'ps4_kit_select_sdl2(inc link main_lib)\n'
                'if(NOT inc STREQUAL "${PREFIX}/include/SDL2" OR NOT link STREQUAL "SDL2::SDL2-static" OR main_lib)\n'
                'message(FATAL_ERROR "modern selection failed")\nendif()\n'
                'unset(SDL2_PREFIX)\nps4_kit_select_sdl2(inc link main_lib)\n'
                'if(NOT inc STREQUAL "${PS4_KIT_ROOT}/include/SDL2" OR NOT main_lib STREQUAL "${PS4_KIT_ROOT}/lib/libSDL2main.a")\n'
                'message(FATAL_ERROR "legacy selection failed")\nendif()\n')
            for n,mode,version,conflict,success in (
                (1,"Debug","2.32.10","OFF",True),
                (2,"Debug","2.0.10","OFF",True),
                (3,"Release","2.32.10","OFF",False),
                (4,"Debug","3.0","OFF",False),
                (5,"Debug","2.32.10","ON",False)):
                result=subprocess.run(["cmake","-S",str(project),"-B",str(root/f"build{n}"),
                                       "-DCMAKE_BUILD_TYPE="+mode,"-DREQUESTED="+version,
                                       "-DCONFLICT="+conflict,"-DPS4_KIT_ROOT="+str(sdk),
                                       "-DPREFIX="+str(prefix)],capture_output=True,text=True)
                self.assertEqual(result.returncode==0,success,result.stdout+result.stderr)

            active=root/"ps4-kit-sdl2/active/debug"
            active.parent.mkdir(parents=True)
            prefix.rename(active)
            (project/"CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.24)\nproject(check NONE)\n'
                'include("' + str(Path(__file__).with_name("PS4KitSDL2.cmake")) + '")\n'
                'ps4_kit_select_sdl2(inc link main_lib)\n'
                'if(SDL2_USE_LEGACY)\n'
                'if(NOT main_lib STREQUAL "${PS4_KIT_ROOT}/lib/libSDL2main.a")\nmessage(FATAL_ERROR "legacy absent")\nendif()\n'
                'else()\n'
                'if(NOT link STREQUAL "SDL2::SDL2-static" OR main_lib)\nmessage(FATAL_ERROR "modern absent")\nendif()\n'
                'get_target_property(found SDL2::SDL2-static IMPORTED_LOCATION)\n'
                'if(NOT found STREQUAL "${EXPECTED}/lib/libSDL2.a")\nmessage(FATAL_ERROR "wrong archive")\nendif()\n'
                'endif()\n')
            cases=[(["-DCMAKE_BUILD_TYPE=Debug"],True),
                   (["-DCMAKE_BUILD_TYPE=Release"],False),
                   (["-DCMAKE_BUILD_TYPE=RelWithDebInfo"],False),
                   (["-DCMAKE_BUILD_TYPE=Debug","-DSDL2_USE_LEGACY=ON"],True),
                   (["-DCMAKE_BUILD_TYPE=Debug","-DSDL2_USE_LEGACY=ON","-DSDL2_PREFIX="+str(active)],False)]
            for n,(args,success) in enumerate(cases):
                result=subprocess.run(["cmake","-S",str(project),"-B",str(root/f"active{n}"),
                                       "-DPS4_KIT_ROOT="+str(sdk),"-DEXPECTED="+str(active),*args],
                                      capture_output=True,text=True)
                self.assertEqual(result.returncode==0,success,result.stdout+result.stderr)
            # Present yet corrupted active provider must never fall back to the SDK.
            (active/"lib/libSDL2.a").write_bytes(b"corrupted")
            result=subprocess.run(["cmake","-S",str(project),"-B",str(root/"bad"),
                                   "-DPS4_KIT_ROOT="+str(sdk),"-DCMAKE_BUILD_TYPE=Debug"],
                                  capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0)
            self.assertIn("Archive SDL2 différente du manifeste",result.stderr)


if __name__=="__main__":
    unittest.main()
