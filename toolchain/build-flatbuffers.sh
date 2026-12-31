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
source "$toolchain/flatbuffers-variant.sh"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/$source_directory"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
if [ "${PS4_KIT_FLATBUFFERS_VARIANT:-default}" = piers ]; then
    patch_file="$toolchain/flatbuffers-23.3.3-check-symbol.patch"
    patch_sha="$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["cmake_patch_sha256"])' "$fb_lock")"
    printf '%s  %s\n' "$patch_sha" "$patch_file" | sha256sum -c -
    patch --directory="$src" -p1 --fuzz=0 <"$patch_file"
fi
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host)
   unset PS4_KIT_MODE
   args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release -DFLATBUFFERS_BUILD_FLATLIB=ON -DFLATBUFFERS_BUILD_FLATC=ON);;
 debug|release)
   export PS4_KIT_MODE="$mode"
   # La cible consomme uniquement le runtime binaire en-têtes (sans parser/flatc).
   args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}" -DFLATBUFFERS_BUILD_FLATLIB=OFF -DFLATBUFFERS_BUILD_FLATC=OFF -DFLATBUFFERS_LOCALE_INDEPENDENT=0);;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DFLATBUFFERS_BUILD_TESTS=OFF -DFLATBUFFERS_BUILD_FLATHASH=OFF -DFLATBUFFERS_BUILD_BENCHMARKS=OFF \
    -DFLATBUFFERS_BUILD_GRPCTEST=OFF -DFLATBUFFERS_BUILD_SHAREDLIB=OFF -DFLATBUFFERS_INSTALL=ON \
    -DFLATBUFFERS_CPP_STD=17 -DFLATBUFFERS_LIBCXX_WITH_CLANG=OFF \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/include/flatbuffers/flatbuffers.h"
if [ "$mode" = host ]; then
    test -s "$out/prefix/lib/libflatbuffers.a"
    test "$("$out/prefix/bin/flatc" --version)" = "flatc version $version"
else
    test ! -e "$out/prefix/bin/flatc" && test ! -e "$out/prefix/lib/libflatbuffers.a"
fi
