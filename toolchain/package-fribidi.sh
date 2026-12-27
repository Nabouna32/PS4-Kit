#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libfribidi.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses/fribidi" "$prefix/lib/cmake/fribidi"
cp "$out/fribidi-1.0.18/COPYING" "$prefix/share/licenses/fribidi/"
cp "$out/fribidi-1.0.18/gen.tab/unidata/ReadMe.txt" "$prefix/share/licenses/fribidi/Unicode-ReadMe.txt"
cp "$toolchain/fribidi.lock.json" "$toolchain/fribidi-1.0.18-cross.patch" "$prefix/share/"
cp "$toolchain/fribidi-config.cmake" "$toolchain/fribidi-config-version.cmake" "$prefix/lib/cmake/fribidi/"
printf '%s\n' "$mode" > "$prefix/share/fribidi-profile"
pc="$prefix/lib/pkgconfig/fribidi.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/fribidi-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/fribidi-artifacts.sha256
)
