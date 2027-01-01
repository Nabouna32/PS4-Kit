#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester le FFmpeg 9.1 riche cible et sa fermeture active."""
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
RICH = runpy.run_path(str(Path(__file__).with_name("resolve-ffmpeg-rich.py")))
SOURCE = ROOT / "toolchain/ffmpeg-rich-target.lock.json"
PROOF = ROOT / "toolchain/ffmpeg-rich-active.lock.json"
MODULES = ("avcodec", "avformat", "avfilter", "avutil", "swscale", "swresample")
DEPENDENCIES = {
    "openssl": "OPENSSL", "dav1d": "DAV1D", "bzip2": "BZIP2", "xz": "XZ",
    "aom": "AOM", "libvpx": "VPX", "soxr": "SOXR", "opus": "OPUS",
    "vorbis": "VORBIS", "ogg": "OGG", "libass": "ASS", "fontconfig": "FONTCONFIG",
    "freetype": "FREETYPE", "harfbuzz": "HARFBUZZ", "expat": "EXPAT",
    "fribidi": "FRIBIDI", "libunibreak": "UNIBREAK", "libpng": "PNG", "brotli": "BROTLI",
}


def roots_for(sdk, mode):
    roots = {"zlib": str(sdk)}
    for name in DEPENDENCIES:
        family, suffix = name, ""
        if name in ("freetype", "harfbuzz"):
            family, suffix = "freetype-rich", name
        elif name in ("ogg", "opus", "vorbis"):
            family, suffix = "xiph", name
        elif name in ("aom", "xz", "fontconfig"):
            family = {"aom": "libaom", "xz": "liblzma", "fontconfig": "fontconfig-rich"}[name]
        roots[name] = str(sdk.parent / ("ps4-kit-" + family) / "active" / mode / suffix)
    return roots


def resolve(sdk, mode, prefix=None):
    if mode not in ("debug", "release") or not sdk.is_absolute() or sdk.resolve() != sdk:
        raise ValueError("SDK ou profil FFmpeg riche cible invalide")
    proof = json.loads(PROOF.read_text())
    source = json.loads(SOURCE.read_text())
    if (proof["schema_version"] != 1 or proof["version"] != "9.1"
            or proof["license_profile"] != "lgpl3" or P["digest"](SOURCE) != proof["source_lock_sha256"]
            or source["sdk_manifest_sha256"] != proof["sdk_manifest_sha256"]):
        raise ValueError("Contrat FFmpeg riche différent")
    family = sdk.parent / "ps4-kit-ffmpeg-rich"
    active = family / "active" / mode
    if prefix is None:
        prefix = active
    elif prefix not in (active, family / "candidate" / mode):
        raise ValueError("Préfixe FFmpeg riche étranger")
    spec = proof["profiles"][mode]
    roots, inputs = RICH["resolve_roots"](mode, sdk, roots_for(sdk, mode), SOURCE, compatible=True,
                                         provider=prefix, package_manifest=spec["manifest_sha256"])
    files = P["verified_inventory"](prefix, {"share/ffmpeg-artifacts.sha256": spec["manifest_sha256"]})
    needed = {"lib/cmake/FFmpeg/FFmpegConfig.cmake", "lib/cmake/FFmpeg/FFmpegConfigVersion.cmake",
              "share/ffmpeg-rich.lock.json", "share/ffmpeg-profile", "share/ffmpeg-license-profile",
              "share/ffmpeg-feature-profile", "share/ffmpeg-dependencies.sha256",
              "share/ffmpeg-zlib.sha256", "share/ffmpeg-zlib.identity",
              "share/ffmpeg-source.sha256", "share/ffmpeg-config-profile",
              "share/ffmpeg-config-components.h", "share/licenses/COPYING.LGPLv3"}
    needed |= {"lib/lib" + name + ".a" for name in MODULES}
    needed |= {"lib/pkgconfig/lib" + name + ".pc" for name in MODULES}
    if (not needed <= files.keys()
            or files["share/ffmpeg-rich.lock.json"] != proof["source_lock_sha256"]
            or files["share/ffmpeg-config-components.h"] != spec["components_sha256"]
            or files["share/ffmpeg-config-profile"] != spec["profile_sha256"]
            or (prefix / "share/ffmpeg-profile").read_text().strip() != mode
            or (prefix / "share/ffmpeg-license-profile").read_text().strip() != "lgpl3"
            or (prefix / "share/ffmpeg-feature-profile").read_text().strip() != "rich"):
        raise ValueError("Paquet FFmpeg riche incomplet ou modifié")
    expected = {f"{source['providers'][mode][name]}  {name}-artifacts.sha256"
                for name in DEPENDENCIES}
    recorded = (prefix / "share/ffmpeg-dependencies.sha256").read_text().splitlines()
    if len(recorded) != len(expected) or set(recorded) != expected:
        raise ValueError("Fermeture de dépendances FFmpeg différente")
    zlib_rows = [f"{P['digest'](sdk / f)}  {Path(f).name}" for f in ("lib/libz.a", "include/zlib.h")]
    if (prefix / "share/ffmpeg-zlib.sha256").read_text().splitlines() != zlib_rows:
        raise ValueError("zlib FFmpeg différente")
    if (prefix / "share/ffmpeg-zlib.identity").read_bytes() != (
            roots["openssl"] / "share/openssl-zlib.identity").read_bytes():
        raise ValueError("Fermeture zlib/OpenSSL différente")
    profile = (prefix / "share/ffmpeg-config-profile").read_text().splitlines()
    if not {"#define CONFIG_GPL 0", "#define CONFIG_NONFREE 0", "#define CONFIG_VERSION3 1"} <= set(profile):
        raise ValueError("Profil de licence FFmpeg différent")
    if f"{proof['source_archive_sha256']}  ffmpeg-9.1.tar.xz" not in (
            prefix / "share/ffmpeg-source.sha256").read_text().splitlines():
        raise ValueError("Source FFmpeg différente")
    for name in MODULES:
        with (prefix / "lib" / ("lib" + name + ".a")).open("rb") as stream:
            if stream.read(8) != b"!<arch>\n":
                raise ValueError("Archive FFmpeg non statique")
    args = ["-DFFMPEG_FEATURE_PROFILE=rich", "-DFFMPEG_LICENSE_PROFILE=lgpl3",
            "-DFFMPEG_ZLIB_LIBRARY=" + str(sdk / "lib/libz.a"),
            "-DFFMPEG_ZLIB_HEADER_DIR=" + str(sdk / "include")]
    args.extend("-DFFMPEG_" + variable + "_ROOT=" + str(roots[name])
                for name, variable in DEPENDENCIES.items())
    return {"prefix": str(prefix), "version": proof["version"], "roots": roots,
            "inputs": inputs, "cmake_args": args}
