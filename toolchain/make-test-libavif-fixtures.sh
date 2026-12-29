#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 SDK AVIF_FULL_HOST AOM_HOST DAV1D_HOST OUTPUT_NEUF" >&2; exit 2; }
sdk=$(realpath -e "$1") prefix=$(realpath -e "$2") aom=$3 dav=$4 out=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/libavif-closure.sh"
avif_closure host full "$sdk" "$aom" "$dav"
grep -Fx host "$prefix/share/libavif-profile"
grep -Fx full "$prefix/share/libavif-feature-profile"
printf '%s\n' "$avif_manifest_data" | cmp - "$prefix/share/libavif-dependencies.sha256"
(cd "$prefix"; sha256sum --quiet -c share/libavif-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$avif_pc"
unset PS4_KIT_MODE
pkg-config --exact-version=1.4.2 libavif
test "$(realpath "$(pkg-config --path libavif)")" = "$prefix/lib/pkgconfig/libavif.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags libavif)"
read -r -a libs <<< "$(pkg-config --static --libs libavif)"
test ! -e "$out"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
clang-${llvm_major} -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libavif.c" "${libs[@]}" -o "$tmp/generator"
mkdir "$out"
"$tmp/generator" "$out"
sha256sum "$out"/original-{8,10,12,420}.avif
