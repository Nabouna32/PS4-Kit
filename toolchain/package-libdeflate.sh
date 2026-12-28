#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libdeflate-profile"
(cd "$prefix"; sha256sum --quiet -c share/libdeflate-artifacts.sha256)
test ! -e "$prefix/lib/cmake/libdeflate/libdeflate-config-upstream.cmake"
mv "$prefix/lib/cmake/libdeflate/libdeflate-config.cmake" "$prefix/lib/cmake/libdeflate/libdeflate-config-upstream.cmake"
cp "$toolchain/libdeflate-config.cmake" "$prefix/lib/cmake/libdeflate/"
(
 cd "$prefix"
 test -z "$(grep -rlF "$out" lib/pkgconfig lib/cmake || true)"
 find . -type f ! -path './share/libdeflate-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libdeflate-artifacts.sha256
)
