#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libpugixml.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses/pugixml"
cp "$out/pugixml-1.16/LICENSE.md" "$prefix/share/licenses/pugixml/"
cp "$toolchain/pugixml.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/pugixml-profile"
printf '%s\n' 'Static C++17 default narrow ABI, XPath/STL/exceptions enabled.' > "$prefix/share/pugixml-build-contract"
pc="$prefix/lib/pkgconfig/pugixml.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
cp "$toolchain/pugixml-profile.cmake" "$prefix/lib/cmake/pugixml/"
config="$prefix/lib/cmake/pugixml/pugixml-config.cmake"
if ! grep -Fx 'include("${CMAKE_CURRENT_LIST_DIR}/pugixml-profile.cmake")' "$config"; then
    sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/pugixml-profile.cmake")' "$config"
fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/pugixml-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/pugixml-artifacts.sha256
)
