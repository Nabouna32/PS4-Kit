#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les API JPEG XL C avec leur fermeture pkg-config réellement sélectionnée."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess

ROOT = Path(__file__).resolve().parents[1]
LOCK = json.loads((ROOT/"toolchain/libjxl.lock.json").read_text())
SDK = runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE = runpy.run_path(str(ROOT/"toolchain/verify-sdk-additive.py"))
INVENTORY = runpy.run_path(str(ROOT/"scripts/promote-provider.py"))


def sha(path):
    if path.resolve()!=path or not path.is_file():
        raise ValueError(f"Fichier absent ou redirigé : {path}")
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def resolve_flags(mode, sdk, prefix, hwy, brotli, lcms, *, threads=True):
    roots = (prefix,hwy,brotli,lcms)
    for path in (sdk,*roots):
        if not path.is_absolute() or path.resolve()!=path:
            raise ValueError("Chemin de qualification non canonique")
    dependencies=[]
    for name,root in zip(("libjxl","highway","brotli","lcms2"),roots):
        if (root/"share"/(name+"-profile")).read_text().strip()!=mode:
            raise ValueError(f"Profil différent : {name}")
        manifest=root/"share"/(name+"-artifacts.sha256")
        fingerprint=sha(manifest)
        files=INVENTORY["verified_inventory"](root,{str(manifest.relative_to(root)):fingerprint})
        if name=="libjxl":
            ADDITIVE["verify_recorded_provider_sdk"](sdk,mode,root,files,fingerprint,
                SDK["verify"],ROOT/"toolchain/sdk-provider-additions.json")
        else:
            dependencies.append(f"{fingerprint}  {name}-artifacts.sha256")
    if (prefix/"share/libjxl-dependencies.sha256").read_text().splitlines()!=dependencies:
        raise ValueError("Fermeture de fabrication JXL différente")
    env=dict(os.environ,PKG_CONFIG_LIBDIR=":".join(str(r/"lib/pkgconfig") for r in roots),LC_ALL="C")
    for key in ("PKG_CONFIG_PATH","PKG_CONFIG_SYSROOT_DIR"):
        env.pop(key,None)
    def pc(*args):
        return subprocess.check_output(["pkg-config",*args],env=env,text=True).strip()
    for name,version,root in (("libjxl","0.13.0",prefix),("libjxl_threads","0.13.0",prefix),
                              ("libjxl_cms","0.13.0",prefix),("libhwy","1.4.0",hwy),
                              ("libbrotlienc","1.2.1",brotli),("libbrotlidec","1.2.1",brotli),
                              ("libbrotlicommon","1.2.1",brotli),("lcms2","2.20",lcms)):
        if pc("--modversion",name)!=version or Path(pc("--path",name))!=root/"lib/pkgconfig"/(name+".pc"):
            raise ValueError(f"Métadonnée pkg-config différente : {name}")
    modules=("libjxl","libjxl_threads") if threads else ("libjxl",)
    cflags=shlex.split(pc("--static","--cflags",*modules))
    libs=shlex.split(pc("--static","--libs",*modules))
    required={"-ljxl","-ljxl_cms","-lhwy","-lbrotlicommon","-lbrotlienc","-lbrotlidec","-llcms2"}
    if threads:
        required.add("-ljxl_threads")
    if (not required<=set(libs) or
        {Path(x[2:]).resolve() for x in libs if x.startswith("-L")}!={r/"lib" for r in roots} or
        {Path(x[2:]).resolve() for x in cflags if x.startswith("-I")}!={r/"include" for r in roots} or
        not {"-DHWY_COMPILE_ONLY_STATIC=1","-DHWY_BASELINE_TARGETS=HWY_SSE4"}<=set(cflags) or
        (mode!="host" and ("-lc++" not in libs or "-lstdc++" in libs))):
        raise ValueError("Fermeture pkg-config incomplète ou divergente")
    return cflags, libs, env


def qualify(mode, sdk, prefix, hwy, brotli, lcms, work):
    if not work.is_absolute() or work.resolve()!=work:
        raise ValueError("Chemin de qualification non canonique")
    cflags, libs, env = resolve_flags(mode,sdk,prefix,hwy,brotli,lcms)
    work.mkdir(parents=True,exist_ok=True)
    source=work/"src"
    source.mkdir(exist_ok=True)
    for name,content in {
        "test.cpp":(ROOT/"toolchain/test-libjxl.cpp").read_bytes(),
        "CMakeLists.txt":("""cmake_minimum_required(VERSION 3.24)
project(jxl_check LANGUAGES CXX)
add_executable(jxl-test test.cpp)
target_compile_features(jxl-test PRIVATE cxx_std_17)
target_compile_options(jxl-test PRIVATE -march=btver2 -Wall -Wextra -Werror D{JXL_CFLAGS})
target_link_libraries(jxl-test PRIVATE D{JXL_LIBS})
""".replace("D{",chr(36)+"{")).encode()
    }.items():
        path=source/name
        if not path.exists() or path.read_bytes()!=content:
            path.write_bytes(content)
    lock=(ROOT/"toolchain/orbis-runtime.lock").read_text().splitlines()
    major=next(x.split("=",1)[1] for x in lock if x.startswith("LLVM_VERSION=")).split(".")[0]
    out=work/"build"
    cmd=["cmake","-S",str(source),"-B",str(out),"-G","Ninja",
         "-DJXL_CFLAGS="+";".join(cflags),"-DJXL_LIBS="+";".join(libs),
         "-DCMAKE_BUILD_TYPE="+("Release" if mode=="host" else mode.capitalize())]
    if mode=="host":
        cmd += [f"-DCMAKE_CXX_COMPILER=clang++-{major}"]
    else:
        cmd += ["-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake")]
    subprocess.run(cmd,check=True,env=env)
    subprocess.run(["cmake","--build",str(out),"--parallel","4"],check=True,env=env)
    executable=out/"jxl-test"
    symbols=subprocess.check_output([f"llvm-nm-{major}","-C","--defined-only",str(executable)],text=True)
    for symbol in ("JxlEncoderCreate","JxlDecoderCreate","JxlThreadParallelRunner","N_SSE4::"):
        if symbol not in symbols:
            raise ValueError(f"Symbole lié absent : {symbol}")
    if re.search(r"::N_(?:AVX2|AVX3|AVX10|AVX512)",symbols):
        raise ValueError("Cible SIMD non Jaguar liée")
    if mode=="host":
        subprocess.run([str(executable)],check=True,env=env)
    print(f"PASS {mode}: {executable.stat().st_size} octets SHA256 {sha(executable)}",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode",choices=("host","debug","release"))
    for name in ("sdk","prefix","highway","brotli","lcms2","work"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    try:
        qualify(args.mode,args.sdk,args.prefix,args.highway,args.brotli,args.lcms2,args.work)
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        parser.exit(1,f"Qualification refusée : {error}\n")
