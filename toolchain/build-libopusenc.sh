#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT OPUS" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4 opus=$(realpath -e "$5")
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out" "$opus"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/libopusenc.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
opussha=$(sha256sum "$opus/share/opus-artifacts.sha256" | cut -d' ' -f1)
if [[ $mode == host ]]; then
 python3 -B "$toolchain/verify-xiph-provider.py" "$(dirname "$opus")" "$mode"
else
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-xiph-provider.py" "$(dirname "$opus")" "$mode" --sdk "$sdk"
fi
grep -Fx "$mode" "$opus/share/opus-profile"
(cd "$opus"; sha256sum --quiet -c share/opus-artifacts.sha256)
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libopusenc-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export PKG_CONFIG_LIBDIR="$opus/lib/pkgconfig"
pkg-config --exact-version=1.6.1 opus
test "$(realpath "$(pkg-config --path opus)")" = "$opus/lib/pkgconfig/opus.pc"
export DEPS_CFLAGS="-I$opus/include -I$opus/include/opus" DEPS_LIBS="-L$opus/lib -lopus -lm"
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major} STRIP=llvm-strip-${llvm_major}
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CFLAGS="-O2 -fPIC";;
 debug|release) export PS4_KIT_MODE="$mode"; export CC="$sdk/bin/ps4-kit-cc"
 args+=(--host=x86_64-unknown-freebsd12)
 if [ "$mode" = debug ]; then export CFLAGS="-g -O2 -fPIC"; else export CFLAGS="-O2 -fPIC"; fi;;
 *) exit 2;;
esac
# Conserver les assertions et leur diagnostic, sans chemin de build dans __FILE__.
export CFLAGS="$CFLAGS -fmacro-prefix-map=$src=libopusenc-$version"
mkdir "$out/build"
(
 cd "$out/build"
 "$src/configure" "${args[@]}" --prefix=/usr --libdir=/usr/lib --disable-shared --enable-static --with-pic --disable-examples --disable-doc
 make -j"${JOBS:-2}"
 make install DESTDIR="$out/stage"
)
mv "$out/stage/usr" "$out/prefix"
test -s "$out/prefix/lib/libopusenc.a"
llvm-ar-${llvm_major} t "$out/prefix/lib/libopusenc.a" >"$out/members.txt"
if grep -Ev '^[a-zA-Z0-9_]+[.]o$' "$out/members.txt"; then
 echo "Membre autre qu'un objet compilé dans libopusenc" >&2; exit 1
fi
test "$(wc -l <"$out/members.txt")" = 6
printf '%s  %s\n' "$opussha" "$opus/share/opus-artifacts.sha256" | sha256sum -c -
(cd "$opus"; sha256sum --quiet -c share/opus-artifacts.sha256)
printf '%s\n' "$opussha" >"$out/opus.identity"
if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 mkdir -p "$out/prefix/share"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
