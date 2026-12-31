#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier FFmpeg riche depuis le fournisseur actif et les arguments générés."""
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
PROVIDER = runpy.run_path(str(ROOT / "toolchain/ffmpeg-rich-active-provider.py"))
CMAKE = """cmake_minimum_required(VERSION 3.22)
project(ffmpeg_info C)
find_package(FFmpeg 9.1 EXACT CONFIG REQUIRED)
add_executable(probe probe.c)
target_compile_definitions(probe PRIVATE PS4KIT_FFMPEG_RICH)
target_link_libraries(probe PRIVATE FFmpeg::FFmpeg)
target_link_options(probe PRIVATE -Wl,-t)
"""
ARCHIVES = {
    "openssl": ("libssl.a", "libcrypto.a"), "dav1d": ("libdav1d.a",),
    "bzip2": ("libbz2.a",), "xz": ("liblzma.a",), "zlib": ("libz.a",),
    "aom": ("libaom.a",), "libvpx": ("libvpx.a",), "soxr": ("libsoxr.a",),
    "opus": ("libopus.a",), "vorbis": ("libvorbisenc.a", "libvorbis.a"),
    "ogg": ("libogg.a",), "libass": ("libass.a",), "fontconfig": ("libfontconfig.a",),
    "freetype": ("libfreetype.a",), "harfbuzz": ("libharfbuzz.a",),
    "expat": ("libexpat.a",), "fribidi": ("libfribidi.a",),
    "libunibreak": ("libunibreak.a",), "libpng": ("libpng16.a",),
    "brotli": ("libbrotlidec.a", "libbrotlicommon.a"),
}


def verify(sdk, work):
    sdk, work = (p.absolute() for p in (sdk, work))
    if any(p.resolve() != p or not p.is_dir() for p in (sdk, work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT / "scripts/disk_guard.py"))["admit_build"](work, 1_500_000_000)

    def info(mode, kind):
        return json.loads(sp.check_output([str(ROOT / "ps4-kit"), "info", str(sdk),
            "--provider", "ffmpeg-rich", "--json", kind, mode], text=True))

    def inspect(artifact):
        sp.run(["python3", "-B", str(ROOT / "toolchain/check-oelf-dynamic.py"), str(artifact)], check=True)
        return hashlib.file_digest(artifact.open("rb"), "sha256").hexdigest()

    with tempfile.TemporaryDirectory(prefix="sdk-ffmpeg-info-", dir=work) as tmp:
        path = Path(tmp)
        (path / "CMakeLists.txt").write_text(CMAKE)
        (path / "probe.c").write_bytes((ROOT / "toolchain/test-ffmpeg.c").read_bytes())
        for mode in ("debug", "release"):
            roots = {n: Path(p) for n, p in PROVIDER["roots_for"](sdk, mode).items()}
            prefix = sdk.parent / "ps4-kit-ffmpeg-rich" / "active" / mode
            archives = [prefix / "lib" / ("lib" + n + ".a") for n in PROVIDER["MODULES"]]
            archives.extend(roots[name] / "lib" / n for name, names in ARCHIVES.items() for n in names)
            cmake, pc = info(mode, "--cmake-args"), info(mode, "--pkg-config-args")
            build = path / (mode + "-cmake")
            sp.run(["cmake", "-G", "Ninja", "-S", str(path), "-B", str(build),
                    "-DCMAKE_TOOLCHAIN_FILE=" + str(sdk / "cmake/ps4-kit.cmake"),
                    "-DCMAKE_BUILD_TYPE=" + mode.capitalize(), *cmake["args"]], check=True)
            CHECK(sp.run(["cmake", "--build", str(build)], capture_output=True, text=True), archives)
            modules = ["lib" + n for n in PROVIDER["MODULES"]]
            for module in modules:
                selected = sp.check_output([*pc["args"], "--path", module], text=True).strip()
                if selected != str(prefix / "lib/pkgconfig" / (module + ".pc")):
                    raise ValueError("Métadonnée FFmpeg concurrente")
            flags = shlex.split(sp.check_output([*pc["args"], "--cflags", "--libs", *modules], text=True))
            out = path / (mode + "-pc")
            CHECK(sp.run([str(sdk / "bin/ps4-kit-cc"), "-std=c17", "-DPS4KIT_FFMPEG_RICH",
                          str(path / "probe.c"), "-Wl,-t", "-Wl,--start-group", *flags,
                          "-Wl,--end-group", "-o", str(out)], capture_output=True, text=True,
                         env=dict(os.environ, PS4_KIT_MODE=mode)), archives)
            print("PASS", mode, "CMake", inspect(build / "probe"), "pkg-config", inspect(out), flush=True)
            if "no work to do" not in sp.check_output(["cmake", "--build", str(build)], text=True):
                raise ValueError("Build non incrémental")
    print("Quatre liaisons Orbis depuis le fournisseur actif, aucun test cible.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("workspace", type=Path)
    args = parser.parse_args()
    verify(args.sdk, args.workspace)
