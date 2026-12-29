#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 BUILD_HOST OUTPUT_NEUF" >&2; exit 2; }
src=$(realpath -e "$1/lcms2-2.20") out=$2
toolchain=$(cd "$(dirname "$0")" && pwd)
test ! -e "$out"
unset PS4_KIT_MODE CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS
cmake -S "$src" -B "$out" -G Ninja -DCMAKE_C_COMPILER=clang-${llvm_major} \
    -DCMAKE_C_FLAGS=-fshort-wchar -DCMAKE_BUILD_TYPE=Release \
    -DLCMS2_BUILD_SHARED=OFF -DLCMS2_BUILD_STATIC=ON -DLCMS2_BUILD_TOOLS=OFF \
    -DLCMS2_BUILD_TESTS=OFF -DLCMS2_WITH_THREADS=ON -DLCMS2_WITH_FASTFLOAT=OFF \
    -DLCMS2_WITH_THREADED_PLUGIN=OFF
cmake --build "$out" --target lcms2 --parallel 2
undefined=$(llvm-nm-${llvm_major} -u "$out/liblcms2.a")
if grep -E "[[:space:]]wcslen$" <<< "$undefined" >/dev/null; then
    echo "Référence libc wcslen inattendue" >&2
    exit 1
fi
# L'hôte utilise wchar32 ; aucune fonction wide libc dans le témoin wchar16.
clang-${llvm_major} -fshort-wchar -std=c17 -Wall -Wextra -Werror -I"$src/include" \
    "$toolchain/test-lcms2.c" "$out/liblcms2.a" -lm -pthread -o "$out/probe"
"$out/probe"
