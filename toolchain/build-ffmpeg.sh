#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 10 ]; } || { echo "Usage : $0 MODE LICENSE_PROFILE SDK ARCHIVE OPENSSL DAV1D BZIP2 XZ OUTPUT [RICH_SPEC]" >&2; exit 2; }
mode=$1 license=$2 sdk=$3 archive=$4 openssl=$5 dav1d=$6 bzip2=$7 xz=$8 out=$9
rich_spec=${10:-}
rich_args=()
case "${PS4_KIT_FFMPEG_TARGET_CANDIDATE:-0}" in
    0) rich_lock=ffmpeg-rich.lock.json ;;
    1)
        [[ -n "$rich_spec" && ( "$mode" == debug || "$mode" == release ) ]] || {
            echo "Le candidat FFmpeg riche est limité aux profils cibles explicites" >&2; exit 2;
        }
        rich_args+=(--target-candidate)
        rich_lock=ffmpeg-rich-target.lock.json
        ;;
    *) echo "Sélection du contrat FFmpeg riche inconnue" >&2; exit 2 ;;
esac
case "$mode" in host|debug|release) ;; *) exit 2;; esac
case "$license" in lgpl3|gpl3) ;; *) echo "Profil de licence explicite lgpl3 ou gpl3 requis" >&2; exit 2;; esac
for path in "$sdk" "$archive" "$openssl" "$dav1d" "$bzip2" "$xz" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
nasm -v | grep -F 'NASM version 3.01'
printf '%s  %s\n' 1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433 "$archive" | sha256sum -c -
for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "xz:$xz"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
done
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/ffmpeg-9.1"
prefix="$out/prefix"
printf '%s  %s\n' e6dc72d5665a1ebd6dcc841de59278dad4ca77ecc47b03f1064a55c3e9ea8bb8 "$source/LICENSE.md" \
    246041b6ecf9bc32d718a62c57877c78b5eb397b6467e74ed7ae2626ab189c30 "$source/COPYING.LGPLv2.1" \
    da7eabb7bafdf7d3ae5e9f223aa5bdc1eece45ac569dc21b3b037520b4464768 "$source/COPYING.LGPLv3" \
    8177f97513213526df2cf6184d8ff986c675afb514d4e68a404010521b880643 "$source/COPYING.GPLv2" \
    8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903 "$source/COPYING.GPLv3" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/ffmpeg-9.1-fd-check.patch"
cp "$toolchain/../runtime/ps4-kit/fd.h" "$source/ps4kit-fd.h"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    zlibpc=/usr/lib/x86_64-linux-gnu/pkgconfig
    zliblib=/usr/lib/x86_64-linux-gnu/libz.a
    zlibinc=/usr/include
    zlibversion=1.3.1
    args+=(--arch=x86_64 --cpu=generic --disable-debug)
else
    export PS4_KIT_MODE="$mode"
    cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
    zlibpc="$sdk/lib/pkgconfig"
    zliblib="$sdk/lib/libz.a"
    zlibinc="$sdk/include"
    zlibversion=1.3
    args+=(--arch=x86_64 --cpu=btver2 --target-os=freebsd --enable-cross-compile '--extra-libs=-Wl,-lSceNet')
    if [ "$mode" = debug ]; then
        args+=(--enable-debug=3 --disable-optimizations)
    else
        args+=(--disable-debug --enable-optimizations)
    fi
fi
declare -A rich_root=()
rich_pc=""; rich_cflags=""; rich_ldflags=""
if [ -n "$rich_spec" ]; then
    resolved=$(python3 -B "$toolchain/resolve-ffmpeg-rich.py" "$mode" "$sdk" "$rich_spec" "${rich_args[@]}")
    while read -r name root; do rich_root[$name]=$root; done <<<"$resolved"
    for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "xz:$xz"; do
        name=${pair%%:*}; root=${pair#*:}; test "$(realpath "$root")" = "${rich_root[$name]}"
    done
    zlibpc="${rich_root[zlib]}/lib/pkgconfig"
    zliblib="${rich_root[zlib]}/lib/libz.a"
    zlibinc="${rich_root[zlib]}/include"
    zlibversion=1.4
    "$toolchain/check-zlib-provider.sh" "$mode" "${rich_root[zlib]}" | cmp - "$openssl/share/openssl-zlib.identity"
    source "$toolchain/fontconfig-closure.sh"
    source "$toolchain/libass-closure.sh"
    libass_closure "$mode" "${rich_root[freetype]}" "${rich_root[expat]}" "${rich_root[harfbuzz]}" "${rich_root[zlib]}" "${rich_root[bzip2]}" "${rich_root[libpng]}" "${rich_root[brotli]}" "${rich_root[fontconfig]}" "${rich_root[fribidi]}" "${rich_root[libunibreak]}"
    libass_manifest | cmp - "${rich_root[libass]}/share/libass-dependencies.sha256"
    # configure checks SoXR via -lsoxr, not its static pkg-config closure.
    if [ "$mode" = host ]; then args+=(--extra-libs=-lm); fi
    for name in aom libvpx soxr ogg opus vorbis libass fontconfig freetype harfbuzz fribidi libunibreak expat libpng brotli; do
        root=${rich_root[$name]}
        rich_pc+=":$root/lib/pkgconfig"
        rich_cflags+=" -I$root/include"
        rich_ldflags+=" -L$root/lib"
    done
    args+=(--enable-libaom --disable-decoder=libaom_av1 --enable-libvpx --enable-libopus --enable-libvorbis --enable-libsoxr --enable-libass)
fi
if [ "$license" = gpl3 ]; then args+=(--enable-gpl); else args+=(--disable-gpl); fi
test -s "$zliblib"
export PKG_CONFIG_LIBDIR="$openssl/lib/pkgconfig:$dav1d/lib/pkgconfig:$bzip2/lib/pkgconfig:$xz/lib/pkgconfig:$zlibpc$rich_pc"
for entry in "openssl:3.5.10" "dav1d:1.5.5" "liblzma:5.8.5" "zlib:$zlibversion"; do
    pkg-config --exact-version="${entry#*:}" "${entry%%:*}"
done
test -s "$bzip2/lib/libbz2.a"
cflags="-I$openssl/include -I$dav1d/include -I$bzip2/include -I$xz/include -I$zlibinc$rich_cflags"
ldflags="-L$openssl/lib -L$dav1d/lib -L$bzip2/lib -L$xz/lib -L${zliblib%/*}$rich_ldflags"
mkdir "$out/build"
(
    cd "$out/build"
    "$source/configure" --prefix="$prefix" --libdir="$prefix/lib" --incdir="$prefix/include" \
        "${args[@]}" --cc="$cc" --cxx="$cxx" --ld="$cc" --ar=llvm-ar-${llvm_major} --ranlib=llvm-ranlib-${llvm_major} \
        --nm=llvm-nm-${llvm_major} --strip=llvm-strip-${llvm_major} --x86asmexe=nasm --host-cc=clang-${llvm_major} --host-ld=clang-${llvm_major} \
        --pkg-config=/usr/bin/pkg-config --pkg-config-flags=--static \
        --extra-cflags="$cflags" --extra-cxxflags="$cflags" --extra-ldflags="$ldflags" \
        --enable-static --disable-shared --enable-pic --enable-runtime-cpudetect --enable-pthreads \
        --disable-autodetect --enable-version3 --disable-nonfree --enable-openssl --disable-libcurl \
        --enable-libdav1d --enable-zlib --enable-bzlib --enable-lzma --enable-iconv \
        --disable-doc --disable-programs --disable-devices --disable-avdevice --disable-stripping
)
for flag in CONFIG_LIBDAV1D CONFIG_OPENSSL CONFIG_VERSION3 CONFIG_RUNTIME_CPUDETECT CONFIG_ZLIB CONFIG_BZLIB CONFIG_LZMA CONFIG_ICONV HAVE_X86ASM HAVE_PTHREADS; do
    grep -Fx "#define $flag 1" "$out/build/config.h"
done
grep -Fx '#define CONFIG_NONFREE 0' "$out/build/config.h"
if [ "$license" = gpl3 ]; then grep -Fx '#define CONFIG_GPL 1' "$out/build/config.h"
else grep -Fx '#define CONFIG_GPL 0' "$out/build/config.h"; fi
for option in CONFIG_LIBDAV1D_DECODER CONFIG_H264_DECODER CONFIG_HEVC_DECODER CONFIG_VP9_DECODER CONFIG_AAC_DECODER CONFIG_PCM_S16LE_DECODER CONFIG_HTTPS_PROTOCOL; do
    grep -Fx "#define $option 1" "$out/build/config_components.h"
done
if [ -n "$rich_spec" ]; then
    for option in CONFIG_LIBAOM CONFIG_LIBVPX CONFIG_LIBOPUS CONFIG_LIBVORBIS CONFIG_LIBSOXR CONFIG_LIBASS; do
        grep -Fx "#define $option 1" "$out/build/config.h"
    done
    for option in CONFIG_LIBAOM_AV1_ENCODER CONFIG_LIBVPX_VP8_ENCODER CONFIG_LIBVPX_VP9_ENCODER CONFIG_LIBOPUS_ENCODER CONFIG_LIBVORBIS_ENCODER CONFIG_ASS_FILTER CONFIG_SUBTITLES_FILTER; do
        grep -Fx "#define $option 1" "$out/build/config_components.h"
    done
    grep -Fx '#define CONFIG_LIBAOM_AV1_DECODER 0' "$out/build/config_components.h"
fi
make -C "$out/build" -j"${JOBS:-2}"
make -C "$out/build" install
if [ -n "$rich_spec" ]; then
    "$toolchain/package-ffmpeg.sh" "$mode" "$license" "$sdk" "$archive" "$openssl" "$dav1d" "$bzip2" "$xz" "$out" "$rich_spec"
else
    "$toolchain/package-ffmpeg.sh" "$mode" "$license" "$sdk" "$archive" "$openssl" "$dav1d" "$bzip2" "$xz" "$out"
fi
