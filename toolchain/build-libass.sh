#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 14 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT FT EXPAT HB ZLIB BZIP2 PNG BROTLI FC FRIBIDI UNIBREAK" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4; shift 4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out" "$@"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
# shellcheck source=fontconfig-closure.sh
source "$toolchain/fontconfig-closure.sh"
# shellcheck source=libass-closure.sh
source "$toolchain/libass-closure.sh"
libass_closure "$mode" "$@"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/libass.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libass-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libass-0.17.5-explicit-fontconfig.patch"
export LC_ALL=C AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$ass_pc_path"
export PKG_CONFIG='pkg-config --static'
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CFLAGS='-O2';;
 debug|release) export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CFLAGS=""; args+=(--host=x86_64-pc-freebsd12);;
 *) exit 2;;
esac
mkdir "$out/build"
(
 cd "$out/build"
 "../libass-$version/configure" --build="$(gcc -dumpmachine)" "${args[@]}" --prefix="$out/prefix" --libdir="$out/prefix/lib" \
    --disable-shared --enable-static --enable-asm --enable-fontconfig --enable-libunibreak --disable-coretext --disable-directwrite \
    --disable-test --disable-compare --disable-profile --disable-fuzz
 for feature in ICONV FONTCONFIG ASM UNIBREAK; do grep -Fx "#define CONFIG_$feature 1" config.h; done
 make -j "${JOBS:-2}"
 make install
)
prefix="$out/prefix"
test -s "$prefix/lib/libass.a"
test -f "$prefix/lib/libass.la"
unlink "$prefix/lib/libass.la"
mkdir -p "$prefix/share/licenses/libass"
cp "$src/COPYING" "$prefix/share/licenses/libass/"
cp "$toolchain/libass.lock.json" "$toolchain/libass-0.17.5-explicit-fontconfig.patch" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libass-profile"
libass_manifest > "$prefix/share/libass-dependencies.sha256"
cp "$out/build/config.h" "$prefix/share/libass-config.h"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' "$prefix/lib/pkgconfig/libass.pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" || true)"
