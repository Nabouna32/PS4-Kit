#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 9 ] || { echo "Usage : $0 MODE LICENSE_PROFILE SDK ARCHIVE OPENSSL DAV1D BZIP2 XZ OUTPUT" >&2; exit 2; }
mode=$1 license=$2 sdk=$3 archive=$4 openssl=$5 dav1d=$6 bzip2=$7 xz=$8 out=$9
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
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-22; cxx=clang++-22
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
if [ "$license" = gpl3 ]; then args+=(--enable-gpl); else args+=(--disable-gpl); fi
test -s "$zliblib"
export PKG_CONFIG_LIBDIR="$openssl/lib/pkgconfig:$dav1d/lib/pkgconfig:$bzip2/lib/pkgconfig:$xz/lib/pkgconfig:$zlibpc"
for entry in "openssl:3.5.10" "dav1d:1.5.5" "liblzma:5.8.5" "zlib:$zlibversion"; do
    pkg-config --exact-version="${entry#*:}" "${entry%%:*}"
done
test -s "$bzip2/lib/libbz2.a"
cflags="-I$openssl/include -I$dav1d/include -I$bzip2/include -I$xz/include -I$zlibinc"
ldflags="-L$openssl/lib -L$dav1d/lib -L$bzip2/lib -L$xz/lib -L${zliblib%/*}"
mkdir "$out/build"
(
    cd "$out/build"
    "$source/configure" --prefix="$prefix" --libdir="$prefix/lib" --incdir="$prefix/include" \
        "${args[@]}" --cc="$cc" --cxx="$cxx" --ld="$cc" --ar=llvm-ar-22 --ranlib=llvm-ranlib-22 \
        --nm=llvm-nm-22 --strip=llvm-strip-22 --x86asmexe=nasm --host-cc=clang-22 --host-ld=clang-22 \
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
make -C "$out/build" -j"${JOBS:-2}"
make -C "$out/build" install
for module in libavcodec libavformat libavfilter libavutil libswscale libswresample; do
    test -s "$prefix/lib/$module.a"
    pc="$prefix/lib/pkgconfig/$module.pc"
    sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
        -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
done
mkdir -p "$prefix/share/licenses"
cp "$source"/COPYING* "$source/LICENSE.md" "$prefix/share/licenses/"
printf '%s\n' "$mode" > "$prefix/share/ffmpeg-profile"
printf '%s\n' "$license" > "$prefix/share/ffmpeg-license-profile"
for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "xz:$xz"; do
    name=${pair%%:*}; root=${pair#*:}
    printf '%s  %s\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name-artifacts.sha256"
done > "$prefix/share/ffmpeg-dependencies.sha256"
sha256sum "$zliblib" "$zlibinc/zlib.h" | sed -E 's|  .*/|  |' > "$prefix/share/ffmpeg-zlib.sha256"
cat > "$prefix/share/ffmpeg-source.sha256" <<'EOF'
# https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
# Signature GPG traditionnelle : FCF986EA15E6E293A5644F10B4322F04D67658D8.
1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433  ffmpeg-9.1.tar.xz
EOF
# Métadonnées de fermeture statique, configuration CMake et qualification
# de consommation à compléter sur les archives effectivement produites.
printf 'Préfixe de travail FFmpeg : %s\n' "$prefix"
