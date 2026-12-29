#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/pugixml.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/pugixml-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE.md" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DBUILD_SHARED_LIBS=OFF -DPUGIXML_BUILD_TESTS=OFF -DPUGIXML_INSTALL=ON -DPUGIXML_INSTALL_SOURCE=OFF \
    -DPUGIXML_WCHAR_MODE=OFF -DPUGIXML_COMPACT=OFF -DPUGIXML_CHARCONV_FLOAT=OFF -DPUGIXML_NO_XPATH=OFF -DPUGIXML_NO_STL=OFF -DPUGIXML_NO_EXCEPTIONS=OFF \
    -DPUGIXML_USE_POSTFIX=OFF -DPUGIXML_USE_VERSIONED_LIBDIR=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    -DCMAKE_CXX_STANDARD=17 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libpugixml.a"
for h in pugixml.hpp pugiconfig.hpp; do cmp "$src/src/$h" "$out/prefix/include/$h"; done
