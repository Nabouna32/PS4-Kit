#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relayer les contrats consommateurs existants, sans inventer une compatibilité."""
from pathlib import Path
import runpy

ROOT=Path(__file__).resolve().parents[1]
FAMILIES={"xiph","libavif-decode","libwebp","libtiff","libtiff-rich","freetype-rich","flatbuffers","flatbuffers-piers","lz4","libarchive-lz4","libvpx","libaom","mpg123","wavpack","soxr","speexdsp","libopusenc","libffi","libtheora","libzip","libsodium","bzip2","liblzma","zstd","ffmpeg-rich","matroska","mbedtls"}


def dependency_pc(roots,inputs):
    result={}
    verified=set(inputs)
    for root in roots:
        for path in sorted(Path(root).glob("lib/pkgconfig/*.pc")):
            if str(path) not in verified or path.resolve()!=path:
                raise ValueError(f"Métadonnée de dépendance non attestée : {path}")
            if path.stem in result and result[path.stem]!=str(path):
                raise ValueError(f"Métadonnée de dépendance ambiguë : {path.stem}")
            result[path.stem]=str(path)
    return result


def qualify(sdk,family,mode):
    if family not in FAMILIES or mode not in ("debug","release"):
        raise ValueError("Famille/profil de qualification non reconnu")
    sdk=sdk.absolute()
    prefix=sdk.parent/("ps4-kit-"+family)/"active"/mode
    args=[]
    pc={}
    config_selection=None
    version=None
    if family=="xiph":
        api=runpy.run_path(str(ROOT/"toolchain/verify-xiph-provider.py"))
        api["qualify"](prefix,mode,sdk)
        args=["-DXIPH_OGG_ROOT="+str(prefix/"ogg"),"-DXIPH_OPUS_ROOT="+str(prefix/"opus")]
    elif family=="libwebp":
        api=runpy.run_path(str(ROOT/"toolchain/image-webp-provider.py"))
        api["resolve"](sdk,mode)
    elif family=="libavif-decode":
        api=runpy.run_path(str(ROOT/"toolchain/image-avif-provider.py"))
        data=api["resolve"](sdk,mode)
        args=["-DAVIF_FEATURE_PROFILE=decode","-DAVIF_DAV1D_ROOT="+data["dav1d"]]
        pc=dependency_pc((data["dav1d"],),data["inputs"])
    elif family=="libtheora":
        api=runpy.run_path(str(ROOT/"toolchain/theora-active-provider.py"))
        data=api["resolve"](sdk,mode)
        ogg=Path(data["ogg"])
        args=["-DTHEORA_OGG_ROOT="+str(ogg)]
        pc=dependency_pc((ogg,),{str(ogg/"lib/pkgconfig/ogg.pc")})
    elif family=="libzip":
        api=runpy.run_path(str(ROOT/"toolchain/libzip-active-provider.py"))
        data=api["resolve"](sdk,mode)
        args=["-DLIBZIP_ZLIB_ROOT="+data["zlib"]]
        args.extend("-DLIBZIP_"+name.upper()+"_ROOT="+root for name,root in data["roots"].items())
        pc=dependency_pc(data["roots"].values(),data["inputs"])
    elif family=="ffmpeg-rich":
        api=runpy.run_path(str(ROOT/"toolchain/ffmpeg-rich-active-provider.py"))
        data=api["resolve"](sdk,mode)
        args=data["cmake_args"]
        version=data["version"]
        pc=dependency_pc((value for name,value in data["roots"].items() if name!="zlib"),data["inputs"])
    elif family in ("bzip2","liblzma","zstd"):
        api=runpy.run_path(str(ROOT/"toolchain/libzip-codec-providers.py"))
        api["qualify_independent"](sdk,mode,family)
    elif family in ("matroska", "mbedtls"):
        api=runpy.run_path(str(ROOT/"toolchain/media-tls-active-provider.py"))
        data=api["resolve"](sdk,family,mode)
        args=data["cmake_args"]
        pc=data["pkg_config_files"]
        version=data["version"]
    elif family=="libsodium":
        api=runpy.run_path(str(ROOT/"toolchain/libsodium-active-provider.py"))
        api["resolve"](sdk,mode)
    elif family=="libffi":
        api=runpy.run_path(str(ROOT/"toolchain/libffi-active-provider.py"))
        api["resolve"](sdk,mode)
    elif family=="libopusenc":
        api=runpy.run_path(str(ROOT/"toolchain/codec-active-provider.py"))
        data=api["resolve"](sdk,family,mode)
        opus=Path(data["opus_root"])
        args=["-DOPUSENC_OPUS_ROOT="+str(opus)]
        # Le résolveur atteste l'inventaire Xiph intégral avant tout export.
        pc=dependency_pc((opus,),{str(opus/"lib/pkgconfig/opus.pc")})
    elif family in ("libvpx","libaom","mpg123","wavpack","soxr","speexdsp"):
        api=runpy.run_path(str(ROOT/"toolchain/codec-active-provider.py"))
        api["resolve"](sdk,family,mode)
    elif family=="libarchive-lz4":
        api=runpy.run_path(str(ROOT/"toolchain/libarchive-lz4-active-provider.py"))
        data=api["resolve"](sdk,mode)
        args=["-DLIBARCHIVE_ZLIB_ROOT="+str(sdk)]
        args.extend("-DLIBARCHIVE_"+name.upper()+"_ROOT="+root for name,root in data["roots"].items())
        pc=dependency_pc(data["roots"].values(),data["inputs"])
    elif family=="lz4":
        api=runpy.run_path(str(ROOT/"toolchain/lz4-active-provider.py"))
        api["resolve"](sdk,mode)
    elif family in ("flatbuffers","flatbuffers-piers"):
        api=runpy.run_path(str(ROOT/"toolchain/flatbuffers-active-provider.py"))
        data=api["resolve"](sdk,family,mode)
        args=["-DFLATBUFFERS_HOST_ROOT="+data["host_root"],
              "-DFLATBUFFERS_HOST_MANIFEST_SHA256="+data["host_manifest"]]
    elif family=="freetype-rich":
        api=runpy.run_path(str(ROOT/"toolchain/ttf-active-provider.py"))
        data=api["resolve"](sdk,mode)
        roots=data["roots"]
        args=["-DFREETYPE_FEATURE_PROFILE=rich-final","-DFREETYPE_ZLIB_ROOT="+str(sdk)]
        names={"harfbuzz":"HARFBUZZ","bzip2":"BZIP2","libpng":"PNG","brotli":"BROTLI"}
        args.extend("-DFREETYPE_"+names[name]+"_ROOT="+roots[name] for name in names)
        pc=dependency_pc((roots[name] for name in ("bzip2","libpng","brotli")),data["inputs"])
        final=Path(roots["freetype"])
        configs=[str(final/"lib/cmake/freetype/freetype-config.cmake"),
                 str(final/"lib/cmake/harfbuzz/harfbuzz-config.cmake")]
        if not set(configs).issubset(data["inputs"]):
            raise ValueError("Configurations finales de la paire de polices non attestées")
        # La configuration dans le paquet HB est réservée au bootstrap.
        # Seul le paquet FT final exporte le CONFIG HarfBuzz consommateur.
        config_selection={"freetype":configs,"harfbuzz":[]}
    else:
        api=runpy.run_path(str(ROOT/"toolchain/image-tiff-provider.py"))
        rich=family=="libtiff-rich"
        data=api["resolve"](sdk,mode,rich=rich)
        names={"xz":"XZ","zstd":"ZSTD","libjpeg-turbo":"JPEG","libwebp":"WEBP"}
        if rich:
            names.update({"lerc":"LERC","libdeflate":"LIBDEFLATE"})
        args=["-DTIFF_FEATURE_PROFILE="+("rich" if rich else "core"),"-DTIFF_ZLIB_ROOT="+str(sdk)]
        args.extend("-DTIFF_"+names[name]+"_ROOT="+data["roots"][name] for name in names)
        pc=dependency_pc(data["roots"].values(),data["inputs"])
    result={"state":"qualified","cmake_args":args,"pkg_config_files":pc}
    if version is not None:
        result["version"]=version
    if config_selection is not None:
        result["cmake_config_selection"]=config_selection
    return result
