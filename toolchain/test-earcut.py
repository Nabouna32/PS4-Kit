#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier le paquet common Earcut en C++17/20, sans produire de PKG."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def qualify(sdk, package):
    sdk, package = sdk.absolute(), package.absolute()
    if (sdk.resolve() != sdk or package.resolve() != package
            or package.name != "common" or not package.is_dir()):
        raise ValueError("SDK et paquet common explicites, non redirigés requis")
    runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))["verify"](sdk)
    version = (sdk / "llvm-version.txt").read_text().strip()
    lock = (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines()
    if "LLVM_VERSION="+version not in lock:
        raise ValueError("Version LLVM du SDK différente de la recette courante")
    major = version.split(".")[0]
    manifest = package / "share/earcut-artifacts.sha256"
    api = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
    fingerprint = api["digest"](manifest)
    count = api["verify"](package.parent, {"common/share/earcut-artifacts.sha256": fingerprint})

    source_lock = ROOT/"toolchain/earcut.lock.json"
    if (package/"share/earcut.lock.json").read_bytes() != source_lock.read_bytes():
        raise ValueError("Verrou source différent")
    declared = json.loads(source_lock.read_text())["files"]
    for original, installed in (("include/mapbox/earcut.hpp", "include/mapbox/earcut.hpp"),
                                ("LICENSE", "licenses/earcut/LICENSE")):
        if api["digest"](package/installed) != declared[original]["sha256"]:
            raise ValueError("Source installée différente du verrou")
    env = dict(os.environ, PKG_CONFIG_LIBDIR=str(package/"lib/pkgconfig"))
    for name in ("PKG_CONFIG_PATH", "PKG_CONFIG_SYSROOT_DIR"):
        env.pop(name, None)
    def pc(option):
        return subprocess.check_output(["pkg-config", option, "earcut"], env=env, text=True).strip()
    flags = shlex.split(pc("--cflags"))
    if (pc("--modversion") != "3.2.5" or len(flags) != 1
            or not flags[0].startswith("-I")
            or Path(flags[0][2:]).resolve() != package/"include" or pc("--libs")):
        raise ValueError("Métadonnées pkg-config non relocalisables ou inattendues")
    print("PASS pkg-config header-only", flush=True)
    with tempfile.TemporaryDirectory(prefix="earcut-test-", dir=ROOT/"build") as temp:
        work = Path(temp)
        src = work/"src"
        src.mkdir()
        (src/"test.cpp").write_bytes((ROOT/"toolchain/test-earcut.cpp").read_bytes())
        (src/"CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.24)
project(earcut_check LANGUAGES CXX)
find_package(earcut 3.2.5 EXACT CONFIG REQUIRED)
add_executable(test-earcut test.cpp)
target_compile_options(test-earcut PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(test-earcut PRIVATE earcut::earcut)
""")
        for mode in ("host", "Debug", "Release"):
            for std in (17, 20):
                out = work/(mode+str(std))
                opts = ["cmake", "-S", str(src), "-B", str(out), "-G", "Ninja",
                        "-Dearcut_DIR="+str(package), f"-DCMAKE_CXX_STANDARD={std}",
                        "-DCMAKE_CXX_STANDARD_REQUIRED=ON"]
                if mode == "host":
                    opts += [f"-DCMAKE_CXX_COMPILER=clang++-{major}", "-DCMAKE_BUILD_TYPE=Release",
                             "-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all"]
                else:
                    opts += ["-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                             "-DCMAKE_BUILD_TYPE="+mode]
                subprocess.run(opts, check=True, stdout=subprocess.DEVNULL)
                subprocess.run(["cmake", "--build", str(out), "--parallel", "2"], check=True)
                exe = out/"test-earcut"
                if mode == "host":
                    subprocess.run([exe], check=True)
                else:
                    subprocess.run(["python3", "-B", str(ROOT/"toolchain/check-oelf-dynamic.py"), str(exe)],check=True)
                print("PASS", mode, std, "ELF bytes", exe.stat().st_size, flush=True)
    print("Manifest", fingerprint, "files", count, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("package", type=Path)
    args = parser.parse_args()
    try:
        qualify(args.sdk, args.package)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Qualification refusée : {error}\n")
