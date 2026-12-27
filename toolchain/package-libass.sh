#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libass-profile"
mkdir -p "$prefix/lib/cmake/libass"
cp "$toolchain/libassConfig.cmake" "$toolchain/libassConfigVersion.cmake" "$prefix/lib/cmake/libass/"
# Préserver les notices des sources assembleur, pas le code.
for src in "$out/libass-0.17.5/libass/x86/"*.asm; do
    awk 'NR==1 || /^;/{print; next} {exit}' "$src" > "$prefix/share/licenses/libass/${src##*/}.notice"
done
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/libass-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libass-artifacts.sha256
)
