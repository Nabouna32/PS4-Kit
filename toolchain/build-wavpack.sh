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
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/wavpack.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/wavpack-$version"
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
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_INSTALL_PREFIX="$out/prefix" \
 -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF \
 -DWAVPACK_BUILD_PROGRAMS=OFF -DWAVPACK_ENABLE_LEGACY=ON -DWAVPACK_ENABLE_DSD=ON \
 -DWAVPACK_ENABLE_THREADS=ON -DWAVPACK_ENABLE_ASM=ON -DWAVPACK_INSTALL_DOCS=OFF
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
mkdir -p "$out/prefix/share/licenses/wavpack"
cp "$src/"{COPYING,AUTHORS} "$out/prefix/share/licenses/wavpack/"

if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 mkdir -p "$out/prefix/share"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
