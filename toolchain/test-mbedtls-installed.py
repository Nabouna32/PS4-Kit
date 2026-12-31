#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Consume the relocated Mbed TLS package via CMake and test X.509 locally."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
def run(*a, **kw): return subprocess.run([str(x) for x in a],check=True,**kw)
def main():
    sdk, candidate=(Path(x).absolute() for x in sys.argv[1:])
    os.environ["PS4_KIT_DISK_GUARD"]="required"
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](candidate.parent,100000000,(candidate,))
    llvm=sdk.parent/("llvm-"+(sdk/"llvm-version.txt").read_text().strip())/"bin"
    with tempfile.TemporaryDirectory(prefix="mbedtls-installed-",dir=candidate.parent) as tmp:
        temp=Path(tmp);src=temp/"consumer";src.mkdir()
        (src/"CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.16)
project(kit_mbedtls C)
find_package(MbedTLS CONFIG REQUIRED)
add_executable(witness ${SOURCE})
target_compile_options(witness PRIVATE -UNDEBUG)
target_link_libraries(witness PRIVATE MbedTLS::mbedtls)
""")
        env=dict(os.environ,PATH=str(llvm)+":/usr/bin:/bin",LC_ALL="C")
        env.pop("PS4_KIT_MODE",None)
        for profile in ("host","debug","release"):
            prefix=candidate/profile
            mode=dict(env)
            args=[f"-DCMAKE_C_COMPILER={llvm}/clang"] if profile=="host" else [f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake"]
            if profile!="host":mode["PS4_KIT_MODE"]=profile
            build=temp/profile
            run("cmake","-S",src,"-B",build,"-G","Ninja",*args,
                f"-DCMAKE_BUILD_TYPE={'Release' if profile=='host' else profile.capitalize()}",
                f"-DMbedTLS_DIR={prefix}/lib/cmake/MbedTLS",
                f"-DSOURCE={ROOT}/toolchain/test-mbedtls-4.3.c",env=mode)
            run("cmake","--build",build,env=mode)
            if profile=="host":run(build/"witness")
        # Fresh local test certificates, no credentials retained or transmitted.
        for name in ("root","foreign"):
            run("openssl","req","-x509","-newkey","ec","-pkeyopt","ec_paramgen_curve:prime256v1",
                "-nodes","-days","2","-subj","/CN=Kit test "+name,"-addext","basicConstraints=critical,CA:TRUE",
                "-keyout",temp/(name+".key"),"-out",temp/(name+".crt"),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        run("openssl","req","-new","-newkey","ec","-pkeyopt","ec_paramgen_curve:prime256v1","-nodes",
            "-subj","/CN=kit.test","-keyout",temp/"leaf.key","-out",temp/"leaf.csr",
            stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        (temp/"ext").write_text("subjectAltName=DNS:kit.test\nextendedKeyUsage=serverAuth\n")
        run("openssl","x509","-req","-in",temp/"leaf.csr","-CA",temp/"root.crt","-CAkey",temp/"root.key",
            "-set_serial","1","-days","1","-extfile",temp/"ext","-out",temp/"leaf.crt",stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        prefix=candidate/"host"
        flags=shlex.split(subprocess.check_output(["pkg-config","--cflags","--libs","--static","mbedtls"],
            env=dict(env,PKG_CONFIG_PATH="",PKG_CONFIG_LIBDIR=str(prefix/"lib/pkgconfig")),text=True))
        exe=temp/"x509"
        run(llvm/"clang","-UNDEBUG",ROOT/"toolchain/test-mbedtls-x509.c",*flags,"-o",exe)
        run(exe,temp/"leaf.crt",temp/"root.crt",temp/"foreign.crt")
if __name__=="__main__": main()
