#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$prefix/share/licenses/lcms2"
cp "$out/lcms2-2.20/LICENSE" "$prefix/share/licenses/lcms2/"
cp "$toolchain/lcms2.lock.json" "$toolchain/lcms2-2.20-portable.patch" "$toolchain/lcms2-2.20-utf16-decode.patch" "$toolchain/lcms2-2.20-mlu-utf32.patch" "$toolchain/lcms2-2.20-wide-no-builtin.patch" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/lcms2-profile"
mv "$prefix/lib/cmake/lcms2/lcms2-config.cmake" "$prefix/lib/cmake/lcms2/lcms2-config-upstream.cmake"
cp "$toolchain/lcms2-config.cmake" "$prefix/lib/cmake/lcms2/"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$prefix/lib/pkgconfig/lcms2.pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
# Pas de dépendance à un chemin libm hôte/SDK absolu.
grep -F 'INTERFACE_LINK_LIBRARIES' "$prefix/lib/cmake/lcms2/lcms2-targets.cmake"
if grep -E 'INTERFACE_LINK_LIBRARIES.*(/usr/|/home/)' "$prefix/lib/cmake/lcms2/lcms2-targets.cmake"; then exit 1; fi
(
 cd "$prefix"
 test ! -d bin
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/lcms2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/lcms2-artifacts.sha256
)
