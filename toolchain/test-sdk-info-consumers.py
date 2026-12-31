#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les consommateurs CMake/PC à partir des arguments générés par info."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
FAMILIES=("xiph","libavif-decode","libwebp","libtiff")
IMAGE_SOURCE=r"""
#include <tiffio.h>
#include <avif/avif.h>
#include <webp/decode.h>
#include <webp/demux.h>
int main(void) {
    if (!TIFFIsCODECConfigured(COMPRESSION_ADOBE_DEFLATE) ||
        !TIFFIsCODECConfigured(COMPRESSION_WEBP)) return 1;
    avifDecoder *decoder=avifDecoderCreate();
    if (!decoder) return 2;
    avifDecoderDestroy(decoder);
    const unsigned char invalid[4]={0};
    WebPData data={invalid,sizeof(invalid)};
    WebPDemuxer *demux=WebPDemux(&data);
    if (demux) {WebPDemuxDelete(demux);return 3;}
    return WebPGetDecoderVersion()>0 ? 0 : 4;
}
"""
CMAKE=r"""
cmake_minimum_required(VERSION 3.22)
project(kit_info_consumer C)
find_package(TIFF 4.7.2 EXACT CONFIG REQUIRED)
find_package(WebP 1.6.0 EXACT CONFIG REQUIRED)
find_package(libavif 1.4.2 EXACT CONFIG REQUIRED)
find_package(Ogg 1.3.6 EXACT CONFIG REQUIRED)
find_package(Opus 1.6.1 EXACT CONFIG REQUIRED)
find_package(FLAC 1.5.0 EXACT CONFIG REQUIRED)
find_package(Vorbis 1.3.7 EXACT CONFIG REQUIRED)
find_package(OpusFile 0.12 EXACT CONFIG REQUIRED)
add_executable(images images.c)
target_link_libraries(images PRIVATE TIFF::TIFF WebP::webpdemux avif)
add_executable(audio audio.c)
target_link_libraries(audio PRIVATE FLAC::FLAC Vorbis::vorbisfile Vorbis::vorbisenc OpusFile::opusfile)
foreach(target images audio)
  target_link_options(${target} PRIVATE -Wl,-t)
endforeach()
"""


def check_trace(result,archives):
    if result.returncode:
        raise ValueError(result.stdout[-5000:]+result.stderr[-5000:])
    for archive in archives:
        names=[str(Path(line.split("(",1)[0].strip()).resolve(strict=True))
               for line in result.stdout.splitlines() if "/"+archive.name in line]
        if str(archive) not in names or any(name!=str(archive) for name in names):
            raise ValueError("Archive non attestée : "+str(archive)+" "+str(names[:3]))


def verify(sdk,work,rich=False):
    sdk,work=(p.absolute() for p in (sdk,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,1_000_000_000)
    def info(mode,kind):
        cmd=[str(ROOT/"ps4-kit"),"info",str(sdk),"--json",kind,mode]
        for family in (("libtiff-rich","libwebp","libavif-decode") if rich else FAMILIES):
            cmd.extend(("--provider",family))
        return json.loads(subprocess.check_output(cmd,text=True))
    with tempfile.TemporaryDirectory(prefix="sdk-info-links-",dir=work) as temp:
        path=Path(temp)
        (path/"images.c").write_text(IMAGE_SOURCE.replace("!TIFFIsCODECConfigured(COMPRESSION_WEBP)",
            "!TIFFIsCODECConfigured(COMPRESSION_WEBP) || !TIFFIsCODECConfigured(COMPRESSION_LERC)") if rich else IMAGE_SOURCE)
        (path/"audio.c").write_bytes((ROOT/"toolchain/test-xiph-audio.c").read_bytes())
        (path/"CMakeLists.txt").write_text("\n".join(line for line in CMAKE.splitlines()
            if not (line.startswith(("find_package(Ogg","find_package(Opus","find_package(FLAC","find_package(Vorbis","add_executable(audio","target_link_libraries(audio"))))
            .replace("foreach(target images audio)","foreach(target images)") if rich else CMAKE)
        for mode in ("debug","release"):
            def package(family):
                return sdk.parent/("ps4-kit-"+family)/"active"/mode
            audio=package("xiph")
            images=(package("libtiff-rich" if rich else "libtiff")/"lib/libtiff.a",package("libavif-decode")/"lib/libavif.a",
                package("dav1d")/"lib/libdav1d.a",package("libwebp")/"lib/libwebp.a",
                package("libwebp")/"lib/libwebpdemux.a",package("libwebp")/"lib/libsharpyuv.a",
                package("libjpeg-turbo")/"lib/libjpeg.a",package("liblzma")/"lib/liblzma.a",
                package("zstd")/"lib/libzstd.a",sdk/"lib/libz.a")
            if rich:
                images+=tuple(p.resolve(strict=True) for p in (package("lerc")/"lib/libLerc.a",
                    package("libdeflate")/"lib/libdeflate.a",sdk/"lib/libc++.a",sdk/"lib/libc++abi.a"))
            sound=tuple(audio/name/"lib"/lib for name,lib in
                (("ogg","libogg.a"),("opus","libopus.a"),("opusfile","libopusfile.a"),
                 ("vorbis","libvorbis.a"),("vorbis","libvorbisenc.a"),("vorbis","libvorbisfile.a"),
                 ("flac","libFLAC.a")))
            cmake=info(mode,"--cmake-args")
            pc=info(mode,"--pkg-config-args")
            build=path/(mode+"-cmake")
            args=["cmake","-G","Ninja","-S",str(path),"-B",str(build),
                  "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                  "-DCMAKE_BUILD_TYPE="+mode.capitalize()]+cmake["args"]
            subprocess.run(args,check=True)
            for target,archives in ((("images",images),) if rich else (("images",images),("audio",sound))):
                result=subprocess.run(["cmake","--build",str(build),"--target",target],
                                      capture_output=True,text=True)
                check_trace(result,archives)
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/target)],check=True)
                modules=["libtiff-4","libavif","libwebpdemux"] if target=="images" else [
                    "opusfile","vorbisfile","vorbisenc","flac"]
                flags=shlex.split(subprocess.check_output(pc["args"]+["--cflags","--libs"]+modules,text=True))
                env=os.environ.copy()
                env["PS4_KIT_MODE"]=mode
                out=path/(mode+"-pc-"+target)
                result=subprocess.run([str(sdk/"bin/ps4-kit-cc"),"-std=c17",str(path/(target+".c")),
                    "-Wl,-t",*flags,"-o",str(out)],capture_output=True,text=True,env=env)
                check_trace(result,archives)
                subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(out)],check=True)
            second=subprocess.check_output(["cmake","--build",str(build)],text=True)
            if "no work to do" not in second:
                raise ValueError("Build non incrémental : "+second)
            print("PASS",mode,("deux ELF images TIFF riche" if rich else "quatre ELF images/audio")+" via arguments CMake et PC générés",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("workspace",type=Path)
    parser.add_argument("--rich",action="store_true")
    args=parser.parse_args()
    try:
        verify(args.sdk,args.workspace,args.rich)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"Consommateurs info refusés : {error}\n")
