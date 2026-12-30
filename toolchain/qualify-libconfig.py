#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier les deux interfaces et produire un seul candidat D/R facultatif."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path, help="Nouveau répertoire candidat D/R")
    args = parser.parse_args()
    sdk, archive, output = (p.absolute() for p in (args.sdk, args.archive, args.output))
    if (not sdk.is_dir() or not archive.is_file() or sdk.resolve() != sdk or archive.resolve() != archive or
            output.resolve() != output or output.exists() or output.is_symlink() or
            not output.parent.is_dir()):
        parser.error("Chemins réels et sortie nouvelle requis")

    def run(*cmd, **kwargs):
        return subprocess.run([str(x) for x in cmd], cwd=ROOT, check=True, **kwargs)

    with tempfile.TemporaryDirectory(prefix="libconfig-qualification-", dir=output.parent) as temp:
        work = Path(temp)
        candidate = work / "candidate"
        candidate.mkdir()
        sources = work / "consumer"
        sources.mkdir()
        for name in ("test-libconfig.c", "test-libconfig.cpp"):
            shutil.copyfile(ROOT / "toolchain" / name, sources / name)
        (sources / "CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.24)
project(libconfig_check LANGUAGES C CXX)
find_package(libconfig 1.8.3 EXACT CONFIG REQUIRED)
add_executable(c-test test-libconfig.c)
add_executable(cxx-test test-libconfig.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE libconfig::config)
target_link_libraries(cxx-test PRIVATE libconfig::config++)
""")
        for mode in ("host", "debug", "release"):
            build = work / mode
            run("bash", ROOT / "toolchain/build-libconfig.sh", mode, sdk, archive, build)
            prefix = candidate / mode if mode != "host" else work / "host-package"
            os.rename(build / "prefix", prefix)
            subprocess.run(["sha256sum", "-c", "share/libconfig-artifacts.sha256"],
                           cwd=prefix, check=True)
            env = dict(os.environ, PKG_CONFIG_LIBDIR=str(prefix / "lib/pkgconfig"))
            for key in ("PKG_CONFIG_PATH", "PKG_CONFIG_SYSROOT_DIR"):
                env.pop(key, None)
            flags = subprocess.check_output(["pkg-config", "--static", "--libs", "libconfig++"],
                                            env=env, text=True).split()
            library_paths = [Path(flag[2:]).resolve() for flag in flags if flag.startswith("-L")]
            if ("-lconfig++" not in flags or "-lconfig" not in flags or
                    library_paths != [prefix / "lib"]):
                raise ValueError("Fermeture pkg-config C++ incomplète")
            consumer = work / (mode + "-consumer")
            cmd = ["cmake", "-S", sources, "-B", consumer, "-G", "Ninja",
                   f"-Dlibconfig_DIR={prefix}/lib/cmake/libconfig",
                   f"-DCMAKE_BUILD_TYPE={'Release' if mode=='host' else mode.capitalize()}"]
            if mode != "host":
                cmd.append(f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake")
            else:
                lock = (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines()
                major = next(line.split("=", 1)[1] for line in lock if line.startswith("LLVM_VERSION=")).split(".")[0]
                cmd.extend([f"-DCMAKE_C_COMPILER=clang-{major}", f"-DCMAKE_CXX_COMPILER=clang++-{major}"])
            run(*cmd)
            run("cmake", "--build", consumer, "--parallel", "4")
            if mode == "host":
                run(consumer / "c-test")
                run(consumer / "cxx-test")
            else:
                manifest = prefix / "share/libconfig-artifacts.sha256"
                print(mode, "manifest", hashlib.sha256(manifest.read_bytes()).hexdigest(), flush=True)
            print("PASS", mode, flush=True)
        if output.exists() or output.is_symlink():
            raise ValueError("Sortie apparue pendant la qualification")
        os.rename(candidate, output)
    print("Candidat D/R qualifié en logiciel, sans exécution cible :", output)


if __name__ == "__main__":
    main()
