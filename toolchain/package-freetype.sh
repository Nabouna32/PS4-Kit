#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE OUTPUT" >&2; exit 2; }
mode=$1 out=$2 prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libfreetype.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/freetype" "$prefix/share"
cat > "$prefix/lib/pkgconfig/freetype2.pc" <<'PC'
prefix=${pcfiledir}/../..
exec_prefix=${prefix}
libdir=${prefix}/lib
includedir=${prefix}/include
freetype_release=2.15.0

Name: FreeType 2
Description: FreeType static (PS4 Kit)
Version: 26.7.20
Libs: -L${libdir} -lfreetype
Cflags: -I${includedir}/freetype2
PC
cp "$toolchain/freetype-config.cmake" "$toolchain/freetype-config-version.cmake" "$prefix/lib/cmake/freetype/"
cp "$toolchain/freetype.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/freetype-profile"
cat > "$prefix/share/freetype-build-contract" <<'CONTRACT'
FreeType release 2.15.0; pkg-config 26.7.20 (libtool current:revision:age).
Prepared by the existing PS4KitFreeType.cmake portable source recipe.
Internal zlib; no external PNG/Brotli/bzip2/HarfBuzz enabled.
CONTRACT
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/freetype-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/freetype-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=26.7.20 freetype2
test "$(pkg-config --variable=freetype_release freetype2)" = 2.15.0
pkg-config --static --cflags --libs freetype2
