#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Rebuild zlib in a fresh graphics workspace, preserving the reference tree.
set -Eeuo pipefail
[[ $# == 3 || $# == 4 ]] || { echo "Usage: $0 WORK RUNTIME ZLIB_ARCHIVE [SOURCE_LOCK]" >&2; exit 2; }
work=$(realpath -e "$1")
runtime=$(realpath -e "$2")
archive=$(realpath -e "$3")
here=$(dirname "$(realpath "$0")")
source "$here/../toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
test -f "$runtime/sysroot/libc-overlay/bits/stat.h"
lock=${4:-$here/orbis-mesa.lock.json}
version=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["zlib"]["version"])' "$lock")
case "$version" in 1.3|1.4) ;; *) echo "Version zlib non qualifiée par la recette" >&2; exit 2;; esac
test ! -e "$work/zlib-$version" && test ! -e "$work/target-zlib" && test ! -e "$work/zlib-build" || exit 1
sha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["zlib"]["sha512"])' "$lock")
printf '%s  %s\n' "$sha" "$archive" | sha512sum -c -
tar -xJf "$archive" -C "$work" --no-same-owner --no-same-permissions
if [ "$version" = 1.4 ]; then
  license=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["zlib"]["license_sha256"])' "$lock")
  printf '%s  %s\n' "$license" "$work/zlib-$version/LICENSE" | sha256sum -c -
fi
args=()
if [ "$version" = 1.4 ]; then
  args=(-DZLIB_BUILD_TESTING=OFF -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_STATIC=ON)
fi
flags="--target=x86_64-pc-freebsd12-elf -D_GNU_SOURCE -D__PS4__ -D__ORBIS__ -D__OPENORBIS__ -fPIC -march=btver2 -fshort-wchar --sysroot=$runtime/base -isystem $runtime/sysroot/libc-overlay -isystem $runtime/base/include"
cmake -G Ninja -S "$work/zlib-$version" -B "$work/zlib-build" -DCMAKE_SYSTEM_NAME=FreeBSD \
  -DCMAKE_C_COMPILER=clang-$llvm_major -DCMAKE_C_FLAGS="$flags" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_AR="$(command -v "llvm-ar-$llvm_major")" -DCMAKE_RANLIB="$(command -v "llvm-ranlib-$llvm_major")" "${args[@]}"
ninja -C "$work/zlib-build" -j "${JOBS:-$(nproc)}" zlibstatic
mkdir -p "$work/target-zlib"/{lib,include}
cp "$work/zlib-build/libz.a" "$work/target-zlib/lib/"
cp "$work/zlib-$version/zlib.h" "$work/zlib-build/zconf.h" "$work/target-zlib/include/"
