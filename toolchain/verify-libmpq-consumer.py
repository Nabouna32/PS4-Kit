#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier pkg-config et CMake pour un candidat libmpq déjà construit."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shlex
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
RECIPE = runpy.run_path(str(HERE/"build-libmpq.py"))
DIGEST = RECIPE["digest"]


def run(cmd, env, cwd):
    subprocess.run([str(s) for s in cmd], env=env, cwd=cwd, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    parser.add_argument("stage", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    sdk, mode, stage, out = args.sdk, args.mode, args.stage, args.out
    if any(not p.is_absolute() or p.resolve()!=p for p in (sdk,stage,out)) or out.exists() or out.is_relative_to(sdk):
        raise ValueError("Chemins absolus, non redirigés et sortie neuve requis")
    prefix = stage/"prefix"
    subprocess.run(["sha256sum","--quiet","-c","share/libmpq-artifacts.sha256"],cwd=prefix,check=True)
    identity=json.loads((prefix/"share/libmpq-dependencies.json").read_text())
    lock=json.loads((HERE/"libmpq.lock.json").read_text())
    if (prefix/"share/libmpq-profile").read_text().strip()!=mode or json.loads((prefix/"share/libmpq.lock.json").read_text())!=lock:
        raise ValueError("Candidat de provenance ou profil différent")
    # Les archives et les en-têtes réellement utilisés restent les mêmes.
    bzip=sdk.parent/"ps4-kit-bzip2"/"active"/mode
    xz=sdk.parent/"ps4-kit-liblzma"/(identity["liblzma"] if mode=="host" else "active")/mode
    zlib=sdk.parent/"ps4-kit-zlib"/identity["zlib"]/"host" if mode=="host" and isinstance(identity["zlib"],str) else sdk
    if mode=="host" and not isinstance(identity["zlib"],str):
        zsha=json.loads((HERE/"libzip.lock.json").read_text())["host_zlib_manifest_sha256"]
        zlib=sdk.parent/"ps4-kit-zlib"/zsha/"host"
    for root,label,key in ((bzip,"bzip2","bzip2"),(xz,"xz","liblzma")):
        if (root/"share"/(label+"-profile")).read_text().strip()!=mode:
            raise ValueError("Profil de compression incompatible")
        manifest=root/"share"/(label+"-artifacts.sha256")
        if DIGEST(manifest)!=identity[key]:
            raise ValueError("Fermeture de compression modifiée")
        subprocess.run(["sha256sum","--quiet","-c",str(manifest)],cwd=root,check=True)
    zidentity={key:DIGEST(zlib/key) for key in ("lib/libz.a","include/zlib.h","include/zconf.h")}
    if isinstance(identity["zlib"],str):
        old = DIGEST(zlib/"share/zlib-artifacts.sha256") if mode=="host" else zidentity["lib/libz.a"]
        if old!=identity["zlib"]:
            raise ValueError("zlib modifiée")
    elif identity["zlib"]!=zidentity:
        raise ValueError("zlib modifiée")
    identity["zlib"]=zidentity
    out.mkdir()
    relocated=out/"relocated"
    shutil.copytree(prefix,relocated)
    # Une copie de contrôle, pas une promotion ni une recompilation.
    sdksha=DIGEST(sdk/"sdk-manifest.json") if mode!="host" else None
    if mode!="host" and (prefix/"share/sdk-manifest.sha256").read_text().strip()!=sdksha:
        raise ValueError("Le témoin doit utiliser le SDK effectivement testé")
    RECIPE["install_metadata"](relocated,mode,lock,identity,sdksha)
    RECIPE["write_manifest"](relocated)
    if DIGEST(relocated/"lib/libmpq.a")!=DIGEST(prefix/"lib/libmpq.a"):
        raise ValueError("Archive changée pendant la préparation")
    env=dict(os.environ)
    for key in ("PKG_CONFIG_PATH","PKG_CONFIG_SYSROOT_DIR","CPATH","LIBRARY_PATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","PS4_KIT_MODE"):
        env.pop(key,None)
    llvm=sdk.parent/("llvm-"+(sdk/"llvm-version.txt").read_text().strip())/"bin"
    env["PATH"]=str(llvm)+":/usr/bin:/bin"
    env["PKG_CONFIG_LIBDIR"]=":".join(str(root/"lib/pkgconfig") for root in (relocated,xz,bzip,zlib))
    if mode!="host":
        env["PS4_KIT_MODE"]=mode
    flags=shlex.split(subprocess.check_output(["pkg-config","--static","--cflags","--libs","libmpq"],env=env,text=True))
    for root,lib in ((relocated,"mpq"),(xz,"lzma"),(bzip,"bz2"),(zlib,"z")):
        if "-l"+lib not in flags or not any(f.startswith("-L") and Path(f[2:]).resolve()==root/"lib" for f in flags):
            raise ValueError("Fermeture pkg-config incomplète : "+lib)
    source=HERE/"test-libmpq.c"
    for language,compiler in (("c","clang"),("c++","clang++")):
        cc=llvm/compiler if mode=="host" else sdk/"bin"/("ps4-kit-cc" if language=="c" else "ps4-kit-c++")
        target=out/("pc-"+language)
        run([cc,"-UNDEBUG","-x",language,source,*flags,"-o",target],env,out)
        if mode=="host":
            run([target,out/("pc-"+language+".mpq")],env,out)
    src=out/"consumer"
    src.mkdir()
    shutil.copyfile(source,src/"test.c")
    shutil.copyfile(source,src/"test.cpp")
    (src/"CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.24)
project(libmpq_check LANGUAGES C CXX)
find_package(LibMPQ 0.9.2 EXACT CONFIG REQUIRED)
find_package(LibMPQ 0.9.2 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
add_executable(cxx-test test.cpp)
foreach(t IN ITEMS c-test cxx-test)
  target_compile_options(${t} PRIVATE -UNDEBUG)
  target_link_libraries(${t} PRIVATE LibMPQ::LibMPQ)
endforeach()
""")
    common=["cmake","-S",src,"-DLibMPQ_DIR="+str(relocated/"lib/cmake/LibMPQ"),
            "-DLIBMPQ_BZIP2_ROOT="+str(bzip),"-DLIBMPQ_LIBLZMA_ROOT="+str(xz),"-DLIBMPQ_ZLIB_ROOT="+str(zlib),
            "-DCMAKE_BUILD_TYPE="+("Debug" if mode=="debug" else "Release")]
    if mode=="host":
        common += ["-DCMAKE_C_COMPILER="+str(llvm/"clang"),"-DCMAKE_CXX_COMPILER="+str(llvm/"clang++")]
    else:
        common += ["-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),"-DPS4_KIT_MODE="+mode]
    build=out/"cmake"
    run([*common,"-B",build],env,out)
    run(["cmake","--build",build,"-j4"],env,out)
    if mode=="host":
        for name in ("c-test","cxx-test"):
            run([build/name,out/(name+".mpq")],env,out)
    wrong=out/"wrong-root"
    wrong.mkdir()
    result=subprocess.run([str(s) for s in [*common,"-B",out/"rejected","-DLIBMPQ_ZLIB_ROOT="+str(wrong)]],
                          env=env,cwd=out,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    (out/"reject.log").write_text(result.stdout)
    if result.returncode==0 or "zlib" not in result.stdout:
        raise ValueError("Fermeture zlib absente acceptée")
    print("PASS",mode,"pkg-config C/C++, CMake C/C++, relocation, missing dependency",flush=True)


if __name__=="__main__":
    main()
