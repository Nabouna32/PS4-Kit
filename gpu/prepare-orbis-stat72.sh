#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Rebuild zlib in a fresh graphics workspace, preserving the reference tree.
set -Eeuo pipefail
[[ $# == 3 ]] || { echo "Usage: $0 WORK RUNTIME ZLIB_ARCHIVE" >&2; exit 2; }
work=$(realpath -e "$1")
runtime=$(realpath -e "$2")
archive=$(realpath -e "$3")
here=$(dirname "$(realpath "$0")")
test -f "$runtime/sysroot/libc-overlay/bits/stat.h"
test ! -e "$work/zlib-1.3" && test ! -e "$work/target-zlib" || exit 1
sha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["zlib"]["sha512"])' "$here/orbis-mesa.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha512sum -c -
tar -xJf "$archive" -C "$work" --no-same-owner --no-same-permissions
flags="--target=x86_64-pc-freebsd12-elf -D_GNU_SOURCE -D__PS4__ -D__ORBIS__ -D__OPENORBIS__ -fPIC -march=btver2 -fshort-wchar --sysroot=$runtime/base -isystem $runtime/sysroot/libc-overlay -isystem $runtime/base/include"
cmake -G Ninja -S "$work/zlib-1.3" -B "$work/zlib-build" -DCMAKE_SYSTEM_NAME=FreeBSD \
  -DCMAKE_C_COMPILER=clang-22 -DCMAKE_C_FLAGS="$flags" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_AR=/usr/bin/llvm-ar-22 -DCMAKE_RANLIB=/usr/bin/llvm-ranlib-22
ninja -C "$work/zlib-build" -j "$(nproc)" zlibstatic
mkdir -p "$work/target-zlib"/{lib,include}
cp "$work/zlib-build/libz.a" "$work/target-zlib/lib/"
cp "$work/zlib-1.3/zlib.h" "$work/zlib-build/zconf.h" "$work/target-zlib/include/"
