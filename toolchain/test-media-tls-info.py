#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relate the SDK CLI arguments to actual Matroska/Mbed TLS archive selection."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CHECK = runpy.run_path(str(ROOT/"toolchain/test-sdk-info-consumers.py"))["check_trace"]
CMAKE = """cmake_minimum_required(VERSION 3.22)
project(kit_media_tls_consumer LANGUAGES C CXX)
find_package(Matroska 1.7.2 EXACT CONFIG REQUIRED)
find_package(MbedTLS 4.3.0 EXACT CONFIG REQUIRED)
add_executable(matroska ${MATROSKA_TEST})
target_compile_features(matroska PRIVATE cxx_std_14)
target_link_libraries(matroska PRIVATE Matroska::matroska)
add_executable(mbedtls ${MBEDTLS_TEST})
target_compile_options(mbedtls PRIVATE -UNDEBUG)
target_link_libraries(mbedtls PRIVATE MbedTLS::mbedtls)
foreach(target matroska mbedtls)
  target_link_options(${target} PRIVATE -Wl,-t)
endforeach()
"""


def verify(sdk, work):
    sdk,work=(p.absolute() for p in (sdk,work))
    if any(p.resolve()!=p or not p.is_dir() for p in (sdk,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,100_000_000)
    llvm=sdk.parent/("llvm-"+(sdk/"llvm-version.txt").read_text().strip())/"bin"
    if not (llvm/"clang").is_file():
        raise ValueError("LLVM actif absent")
    def info(mode,kind):
        cmd=[str(ROOT/"ps4-kit"),"info",str(sdk),"--json",kind,mode,
             "--provider","matroska","--provider","mbedtls"]
        return json.loads(subprocess.check_output(cmd,text=True))
    with tempfile.TemporaryDirectory(prefix="media-tls-info-",dir=work) as tmp:
        path=Path(tmp)
        (path/"CMakeLists.txt").write_text(CMAKE)
        for mode in ("debug","release"):
            cmake,pc=info(mode,"--cmake-args"),info(mode,"--pkg-config-args")
            utf=sdk.parent/"ps4-kit-utfcpp/active/common/share/utf8cpp/cmake"
            if f"-Dutf8cpp_DIR={utf}" not in cmake["args"]:
                raise ValueError("UtfCpp non attesté")
            if pc["modules"].get("utf8cpp")!=str(sdk.parent/"ps4-kit-utfcpp/active/common/lib/pkgconfig/utf8cpp.pc"):
                raise ValueError("UtfCpp pkg-config non attesté")
            build=path/(mode+"-cmake")
            env=dict(os.environ,PS4_KIT_MODE=mode,PATH=str(llvm)+":/usr/bin:/bin",LC_ALL="C")
            args=["cmake","-G","Ninja","-S",str(path),"-B",str(build),
                  f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake",
                  f"-DCMAKE_BUILD_TYPE={mode.capitalize()}",
                  f"-DMATROSKA_TEST={ROOT}/toolchain/test-matroska.cpp",
                  f"-DMBEDTLS_TEST={ROOT}/toolchain/test-mbedtls-4.3.c"]+cmake["args"]
            subprocess.run(args,check=True,env=env)
            targets=[("matroska","ps4-kit-c++","test-matroska.cpp",["libmatroska"],["libmatroska.a","libebml.a"]),
                     ("mbedtls","ps4-kit-cc","test-mbedtls-4.3.c",["mbedtls"],["libmbedtls.a","libmbedx509.a","libtfpsacrypto.a"])]
            for family,compiler,source,modules,names in targets:
                prefix=sdk.parent/("ps4-kit-"+family)/"active"/mode/"lib"
                archives=[prefix/name for name in names]
                result=subprocess.run(["cmake","--build",str(build),"--target",family],capture_output=True,text=True,env=env)
                CHECK(result,archives)
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/family)],check=True)
                flags=shlex.split(subprocess.check_output(pc["args"]+["--cflags","--libs"]+modules,text=True))
                out=path/(mode+"-pc-"+family)
                result=subprocess.run([str(sdk/"bin"/compiler),"-UNDEBUG",str(ROOT/"toolchain"/source),
                     "-Wl,-t",*flags,"-o",str(out)],capture_output=True,text=True,env=env)
                CHECK(result,archives)
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(out)],check=True)
            second=subprocess.check_output(["cmake","--build",str(build)],text=True,env=env)
            if "no work to do" not in second:
                raise ValueError("Build non incrémental : "+second)
            print("PASS",mode,"4 ELF via SDK info CMake et pkg-config ; deuxième Ninja sans travail",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("workspace",type=Path)
    args=parser.parse_args()
    verify(args.sdk,args.workspace)
