#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualification réutilisable des fournisseurs statiques C/C++."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def validate_paths(sdk, archive, output):
    sdk, archive, output = (p.absolute() for p in (sdk, archive, output))
    if (not sdk.is_dir() or not archive.is_file() or sdk.resolve() != sdk
            or archive.resolve() != archive or output.is_relative_to(sdk)
            or output.resolve() != output or output.exists() or output.is_symlink()
            or not output.parent.is_dir()
            or any((parent / "sdk-manifest.json").exists() for parent in output.parents)):
        raise ValueError("Chemins réels et sortie nouvelle hors SDK requis")
    return sdk, archive, output


def qualify(provider, sources_map, cmake, pc_name, required_libs, cmake_package=None,
            host_executables=("c-test", "cxx-test"), inspect=None):
    cmake_package = cmake_package or provider
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path, help="Nouveau répertoire candidat D/R")
    args = parser.parse_args()
    try:
        sdk, archive, output = validate_paths(args.sdk, args.archive, args.output)
    except ValueError as error:
        parser.error(str(error))

    def run(*cmd, **kwargs):
        return subprocess.run([str(x) for x in cmd], cwd=ROOT, check=True, **kwargs)

    with tempfile.TemporaryDirectory(prefix=provider+"-qualification-", dir=output.parent) as temp:
        work = Path(temp)
        candidate = work / "candidate"
        candidate.mkdir()
        sources = work / "consumer"
        sources.mkdir()
        for name, source in sources_map.items():
            shutil.copyfile(ROOT / "toolchain" / source, sources / name)
        (sources / "CMakeLists.txt").write_text(cmake)
        for mode in ("host", "debug", "release"):
            build = work / mode
            run("bash", ROOT / "toolchain" / ("build-" + provider + ".sh"), mode, sdk, archive, build)
            prefix = candidate / mode if mode != "host" else work / "host-package"
            os.rename(build / "prefix", prefix)
            subprocess.run(["sha256sum", "-c", "share/" + provider + "-artifacts.sha256"],
                           cwd=prefix, check=True)
            env = dict(os.environ, PKG_CONFIG_LIBDIR=str(prefix / "lib/pkgconfig"))
            for key in ("PKG_CONFIG_PATH", "PKG_CONFIG_SYSROOT_DIR"):
                env.pop(key, None)
            flags = subprocess.check_output(["pkg-config", "--static", "--libs", pc_name],
                                            env=env, text=True).split()
            library_paths = [Path(flag[2:]).resolve() for flag in flags if flag.startswith("-L")]
            if (not set(required_libs) <= set(flags) or library_paths != [prefix / "lib"]):
                raise ValueError("Fermeture pkg-config incomplète ou non relocalisable")
            consumer = work / (mode + "-consumer")
            cmd = ["cmake", "-S", sources, "-B", consumer, "-G", "Ninja",
                   f"-D{cmake_package}_DIR={prefix}/lib/cmake/{cmake_package}",
                   f"-DCMAKE_BUILD_TYPE={'Release' if mode=='host' else mode.capitalize()}"]
            if mode != "host":
                cmd.append(f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake")
            else:
                lock = (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines()
                major = next(line.split("=", 1)[1] for line in lock if line.startswith("LLVM_VERSION=")).split(".")[0]
                cmd.extend([f"-DCMAKE_C_COMPILER=clang-{major}", f"-DCMAKE_CXX_COMPILER=clang++-{major}"])
            run(*cmd)
            run("cmake", "--build", consumer, "--parallel", "4")
            if inspect is not None:
                inspect(mode, prefix, consumer)
            if mode == "host":
                for executable in host_executables:
                    run(consumer / executable)
            else:
                manifest = prefix / "share" / (provider + "-artifacts.sha256")
                print(mode, "manifest", hashlib.sha256(manifest.read_bytes()).hexdigest(), flush=True)
            print("PASS", mode, flush=True)
        if output.exists() or output.is_symlink():
            raise ValueError("Sortie apparue pendant la qualification")
        os.rename(candidate, output)
    print("Candidat D/R qualifié en logiciel, sans exécution cible :", output)

