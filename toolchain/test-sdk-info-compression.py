#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les trois codecs indépendants depuis les arguments info attestés."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess as sp
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CHECK = runpy.run_path(str(ROOT / "toolchain/test-sdk-info-consumers.py"))["check_trace"]
CODECS = (
    ("bzip2", "bzip2", "libbz2.a", "BZip2", "1.0.8", "BZip2::BZip2"),
    ("liblzma", "liblzma", "liblzma.a", "liblzma", "5.8.5", "liblzma::liblzma"),
    ("zstd", "libzstd", "libzstd.a", "zstd", "1.6.0", "zstd::libzstd_static"),
)


def verify(sdk, work):
    sdk, work = (p.absolute() for p in (sdk, work))
    if any(p.resolve() != p or not p.is_dir() for p in (sdk, work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT / "scripts/disk_guard.py"))["admit_build"](work, 100_000_000)

    def info(mode, kind):
        cmd = [str(ROOT / "ps4-kit"), "info", str(sdk), "--json", kind, mode]
        for family, *_ in CODECS:
            cmd.extend(("--provider", family))
        return json.loads(sp.check_output(cmd, text=True))

    def inspect(artifact):
        sp.run(["python3", "-B", str(ROOT / "toolchain/check-oelf-dynamic.py"), str(artifact)], check=True)
        return hashlib.sha256(artifact.read_bytes()).hexdigest()

    with tempfile.TemporaryDirectory(prefix="sdk-compression-info-", dir=work) as temp:
        path = Path(temp)
        cmake_text = ["cmake_minimum_required(VERSION 3.22)", "project(compression_info C)"]
        for family, _, _, package, version, target in CODECS:
            source = path / (family + ".c")
            source.write_bytes((ROOT / "toolchain" / ("test-" + family + ".c")).read_bytes())
            cmake_text.extend((f"find_package({package} {version} EXACT CONFIG REQUIRED)",
                               f"add_executable({family} {source.name})",
                               f"target_link_libraries({family} PRIVATE {target})",
                               f"target_link_options({family} PRIVATE -Wl,-t)"))
        (path / "CMakeLists.txt").write_text("\n".join(cmake_text) + "\n")
        for mode in ("debug", "release"):
            cmake, pc = info(mode, "--cmake-args"), info(mode, "--pkg-config-args")
            build = path / (mode + "-cmake")
            sp.run(["cmake", "-G", "Ninja", "-S", str(path), "-B", str(build),
                    "-DCMAKE_TOOLCHAIN_FILE=" + str(sdk / "cmake/ps4-kit.cmake"),
                    "-DCMAKE_BUILD_TYPE=" + mode.capitalize(), *cmake["args"]], check=True)
            env = dict(os.environ, PS4_KIT_MODE=mode)
            for family, module, archive_name, *_ in CODECS:
                prefix = sdk.parent / ("ps4-kit-" + family) / "active" / mode
                archive = prefix / "lib" / archive_name
                CHECK(sp.run(["cmake", "--build", str(build), "--target", family],
                             capture_output=True, text=True), [archive])
                expected_pc = prefix / "lib/pkgconfig" / (module + ".pc")
                selected_pc = sp.check_output([*pc["args"], "--path", module], text=True).strip()
                if selected_pc != str(expected_pc):
                    raise ValueError("Métadonnée concurrente : " + module)
                flags = shlex.split(sp.check_output([*pc["args"], "--cflags", "--libs", module], text=True))
                out = path / (mode + "-pc-" + family)
                CHECK(sp.run([str(sdk / "bin/ps4-kit-cc"), "-std=c17", str(path / (family + ".c")),
                              "-Wl,-t", *flags, "-o", str(out)], capture_output=True, text=True, env=env),
                      [archive])
                print("PASS", mode, family, "CMake", inspect(build / family),
                      "pkg-config", inspect(out), flush=True)
            if "no work to do" not in sp.check_output(["cmake", "--build", str(build)], text=True):
                raise ValueError("Build non incrémental")
    print("Douze liaisons Orbis, aucun test cible ni changement des fournisseurs.", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("workspace", type=Path)
    args = parser.parse_args()
    verify(args.sdk, args.workspace)
