#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/libcdio.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libcdio-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" <"$toolchain/libcdio-2.4.0-image-only.patch"
patch -p1 --fuzz=0 -d "$src" <"$toolchain/libcdio-2.4.0-stat-ownership.patch"
mkdir "$out/build" "$out/empty-pkgconfig"
export LC_ALL=C PS4_KIT_IMAGE_ONLY=yes PKG_CONFIG_LIBDIR="$out/empty-pkgconfig"
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
build=$("$src/config.guess")
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CXX=clang++-${llvm_major} CFLAGS="-O2 -g0" CXXFLAGS="-O2 -g0"; host=$build;;
 debug|release) export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++"; host=x86_64-unknown-freebsd12
 if [ "$mode" = debug ]; then export CFLAGS=-g CXXFLAGS=-g; else export CFLAGS=-O2 CXXFLAGS=-O2; fi;;
 *) exit 2;;
esac
export PKG_CONFIG=pkg-config
cd "$out/build"
"$src/configure" --build="$build" --host="$host" --prefix="$out/prefix" --libdir="$out/prefix/lib" \
  --enable-cxx --disable-shared --enable-static --disable-example-progs --disable-cpp-progs \
  --without-cd-drive --without-cd-info --without-cdda-player --without-cd-read \
  --without-iso-info --without-iso-read --enable-rock --enable-joliet --disable-cddb --disable-vcd-info \
  --without-libiconv-prefix --disable-dependency-tracking --disable-maintainer-mode
if grep -E '^#define HAVE_(AIX|DARWIN|FREEBSD|LINUX|NETBSD|SOLARIS|WIN32|OS2)_CDROM ' config.h; then
    echo "Pilote physique inattendu" >&2; exit 1
fi
make -C lib -j2
make -C lib install
make -C include install
for name in libcdio libcdio++ libiso9660 libiso9660++ libudf; do
    test -s "$out/prefix/lib/$name.a"
    test -s "$out/build/$name.pc"
done
test -s "$out/prefix/include/cdio++/iso9660.hpp"
