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
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/mpg123.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xjf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/mpg123-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_ASM_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
cmake -S "$src/ports/cmake" -B "$out/build" -G Ninja "${args[@]}" \
 -DBUILD_SHARED_LIBS=OFF -DBUILD_LIBOUT123=OFF -DBUILD_PROGRAMS=OFF -DPORTABLE_API=OFF \
 -DNETWORK=OFF -DNO_BUFFER=ON -DUSE_MODULES=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON
cmake --build "$out/build" --target libmpg123 --parallel "${JOBS:-2}"
mkdir -p "$out/prefix/lib" "$out/prefix/include" "$out/prefix/share/licenses/mpg123"
cp "$out/build/src/libmpg123/libmpg123.a" "$out/prefix/lib/"
cp "$src/src/include/"{mpg123,fmt123}.h "$out/prefix/include/"
cp "$src/"{COPYING,AUTHORS} "$out/prefix/share/licenses/mpg123/"

if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
