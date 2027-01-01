#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/speexdsp.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/speexdsp-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export PKG_CONFIG_LIBDIR=/nonexistent
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major} STRIP=llvm-strip-${llvm_major}
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CFLAGS="-O2 -fPIC";;
 debug|release) export PS4_KIT_MODE="$mode"; export CC="$sdk/bin/ps4-kit-cc"
 args+=(--host=x86_64-unknown-freebsd12)
 if [ "$mode" = debug ]; then export CFLAGS="-g -O2 -fPIC"; else export CFLAGS="-O2 -fPIC"; fi;;
 *) exit 2;;
esac
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
export CFLAGS="$CFLAGS -fmacro-prefix-map=$src=speexdsp-$version"
mkdir "$out/build"
(
 cd "$out/build"
 "$src/configure" "${args[@]}" --prefix=/usr --libdir=/usr/lib --disable-shared --enable-static --with-pic --disable-examples --enable-sse --disable-neon --disable-fixed-point --with-fft=smallft
 make -j"${JOBS:-2}"
 make install DESTDIR="$out/stage"
)
mv "$out/stage/usr" "$out/prefix"
test -s "$out/prefix/lib/libspeexdsp.a"
mkdir -p "$out/prefix/share/licenses/speexdsp"
cp "$src/"{COPYING,AUTHORS} "$out/prefix/share/licenses/speexdsp/"
printf '%s\n' "$mode" >"$out/build-profile"

if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 mkdir -p "$out/prefix/share"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
