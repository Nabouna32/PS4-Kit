#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualify Mbed TLS 4.3.0 without modifying or promoting the active SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shlex
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
LOCK_PATH = ROOT / "toolchain/mbedtls-4.3.lock.json"
LOCK = json.loads(LOCK_PATH.read_text())

def require(ok, message):
    if not ok: raise ValueError(message)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def run(*args, **kwargs):
    return subprocess.run([str(x) for x in args], check=True, **kwargs)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archives", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    sdk, archives, output = (x.absolute() for x in (args.sdk, args.archives, args.output))
    require(all(x.resolve()==x for x in (sdk, archives, output)) and not output.exists()
            and output.parent.is_dir() and not output.is_relative_to(sdk), "Output must be new and outside SDK")
    sdksha=sha(sdk/"sdk-manifest.json")
    verify_sdk=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))["verify"]
    verify_sdk(sdk,expect_manifest_sha256=sdksha)
    archive=archives/"mbedtls-4.3.0.tar.bz2"
    sidecar=archives/"mbedtls-4.3.0-sha256sum.txt"
    require(sha(archive)==LOCK["source"]["sha256"] and sha(sidecar)==LOCK["source"]["checksum_sha256"]
            and sidecar.read_text().split()==[LOCK["source"]["sha256"],archive.name], "Source digest mismatch")
    os.environ["PS4_KIT_DISK_GUARD"]="required"
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](output.parent, 3000000000, (archives,))
    llvm=sdk.parent/("llvm-"+(sdk/"llvm-version.txt").read_text().strip())/"bin"
    env=dict(os.environ,PATH=str(llvm)+":/usr/bin:/bin",LC_ALL="C")
    for key in ("CC","CXX","CFLAGS","CXXFLAGS","CPPFLAGS","LDFLAGS","LIBS","PKG_CONFIG_PATH",
                "PKG_CONFIG_LIBDIR","PKG_CONFIG_SYSROOT_DIR","CPATH","LIBRARY_PATH","PS4_KIT_MODE"):
        env.pop(key,None)
    with tempfile.TemporaryDirectory(prefix="mbedtls-qualification-",dir=output.parent) as temp:
        work=Path(temp)
        with tarfile.open(archive) as tf:
            require(all(Path(m.name).parts[0]=="mbedtls-4.3.0" and ".." not in Path(m.name).parts
                        and (m.isfile() or m.isdir() or m.issym() or m.islnk()) for m in tf.getmembers()), "Invalid archive")
            tf.extractall(work,filter="data")
        src=work/"mbedtls-4.3.0"
        for name,value in LOCK["license_sha256"].items():
            require(sha(src/name)==value,"License mismatch "+name)
        candidate=work/"candidate";candidate.mkdir()
        for profile in ("host","debug","release"):
            prefix=candidate/profile
            mode_env=dict(env)
            if profile=="host":
                options=[f"-DCMAKE_C_COMPILER={llvm}/clang"]
            else:
                mode_env["PS4_KIT_MODE"]=profile
                options=[f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake"]
            if profile=="debug":
                # One target adaptation, applied only after the stock host build.
                config=src/"tf-psa-crypto/include/psa/crypto_config.h"
                text=config.read_text()
                require(text.count("\n#define MBEDTLS_PSA_BUILTIN_GET_ENTROPY\n")==1 and
                        text.count("\n//#define MBEDTLS_PSA_DRIVER_GET_ENTROPY\n")==1,"Entropy config drift")
                config.write_text(text.replace("\n#define MBEDTLS_PSA_BUILTIN_GET_ENTROPY\n",
                                         "\n//#define MBEDTLS_PSA_BUILTIN_GET_ENTROPY\n")
                                  .replace("\n//#define MBEDTLS_PSA_DRIVER_GET_ENTROPY\n",
                                         "\n#define MBEDTLS_PSA_DRIVER_GET_ENTROPY\n"))
                shutil.copyfile(ROOT/"toolchain/mbedtls-orbis-entropy.c",src/"orbis-entropy.c")
                cmake=src/"CMakeLists.txt";text=cmake.read_text()
                marker='add_subdirectory(tf-psa-crypto)'
                require(text.count(marker)==1,"CMake target drift")
                text=text.replace(marker,marker+'\ntarget_sources(tfpsacrypto PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/orbis-entropy.c")',1)
                cmake.write_text(text)
                library=src/"library/CMakeLists.txt"
                text=library.read_text()
                require("add_library(${mbedtls_target}" in text,"Mbed TLS network target drift")
                library.write_text(text+"\ntarget_link_libraries(${mbedtls_target} PUBLIC SceNet)\n")
            build=work/(profile+"-build")
            run("cmake","-S",src,"-B",build,"-G","Ninja",*options,
                f"-DCMAKE_BUILD_TYPE={'Release' if profile=='host' else profile.capitalize()}",
                f"-DCMAKE_INSTALL_PREFIX={prefix}","-DCMAKE_INSTALL_LIBDIR=lib","-DENABLE_PROGRAMS=OFF",
                "-DENABLE_TESTING=OFF","-DUSE_STATIC_MBEDTLS_LIBRARY=ON","-DUSE_SHARED_MBEDTLS_LIBRARY=OFF",
                "-DCMAKE_POSITION_INDEPENDENT_CODE=ON","-DMBEDTLS_FATAL_WARNINGS=OFF",
                "-DFETCHCONTENT_FULLY_DISCONNECTED=ON",env=mode_env)
            run("cmake","--build",build,"--parallel","4",env=mode_env)
            run("cmake","--install",build,env=mode_env)
            a,b=prefix/"lib/libtfpsacrypto.a",prefix/"lib/libmbedcrypto.a"
            require(a.is_file() and b.is_file() and sha(a)==sha(b),"Legacy alias differs")
            b.unlink();os.link(a,b) # upstream alias, one physical archive
            for pc in (prefix/"lib/pkgconfig").glob("*.pc"):
                text=pc.read_text();require(sum(l.startswith("prefix=") for l in text.splitlines())==1,"PC malformed")
                pc.write_text("\n".join("prefix=${pcfiledir}/../.." if l.startswith("prefix=") else l
                                        for l in text.splitlines())+"\n")
            if profile!="host":
                pc=prefix/"lib/pkgconfig/mbedtls.pc"
                text=pc.read_text()
                require("Libs.private:" not in text,"Upstream private libraries changed")
                pc.write_text(text+"Libs.private: -lSceNet\n")
            for name in LOCK["license_sha256"]:
                dst=prefix/"share/licenses/mbedtls"/name;dst.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(src/name,dst)
            shutil.copyfile(LOCK_PATH,prefix/"share/mbedtls-4.3.lock.json")
            (prefix/"share/mbedtls-profile").write_text(profile+"\n")
            (prefix/"share/sdk-manifest.sha256").write_text(sdksha+"\n")
            for pc in (prefix/"lib/pkgconfig").glob("*.pc"):
                require(str(work) not in pc.read_text(),"Nonrelocatable pkg-config")
            for cm in (prefix/"lib/cmake").rglob("*.cmake"):
                require(str(work) not in cm.read_text(),"Nonrelocatable CMake config")
            pcenv=dict(mode_env,PKG_CONFIG_LIBDIR=str(prefix/"lib/pkgconfig"))
            flags=shlex.split(subprocess.check_output(["pkg-config","--cflags","--libs","--static","mbedtls"],env=pcenv,text=True))
            compiler=llvm/"clang" if profile=="host" else sdk/"bin/ps4-kit-cc"
            binary=work/(profile+"-witness")
            run(compiler,"-UNDEBUG",ROOT/"toolchain/test-mbedtls-4.3.c",*flags,"-o",binary,env=mode_env)
            if profile=="host":
                run(binary)
                driver=work/"driver-test"
                run(compiler,"-UNDEBUG","-I"+str(prefix/"include"),ROOT/"toolchain/mbedtls-orbis-entropy.c",
                    ROOT/"toolchain/test-mbedtls-entropy-driver.c","-o",driver,env=mode_env)
                run(driver)
            else:
                run(llvm/"llvm-readelf","-d",binary)
                symbols=subprocess.check_output([llvm/"llvm-nm","--defined-only",a],text=True)
                require("mbedtls_platform_get_entropy" in symbols,"Driver not exported")
            files=sorted(f for f in prefix.rglob("*") if f.is_file())
            require(not any(f.is_symlink() or ".so" in f.name for f in prefix.rglob("*")),"Not a static regular package")
            manifest=prefix/"share/mbedtls-artifacts.sha256"
            manifest.write_text("".join(f"{sha(f)}  {f.relative_to(prefix).as_posix()}\n" for f in files))
            run("sha256sum","-c","--quiet",manifest,cwd=prefix)
            print("PASS",profile,len(files),sha(manifest),flush=True)
        verify_sdk(sdk,expect_manifest_sha256=sdksha)
        require(not output.exists() and not output.is_symlink(),"Output appeared")
        candidate.rename(output)

if __name__=="__main__":
    main()
