#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
{ [ "$#" = 2 ] || [ "$#" = 7 ]; } || { echo "Usage : $0 MODE OUTPUT [rich-bootstrap ZLIB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 out=$2 prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
feature=autonomous
if [ "$#" = 7 ]; then
    feature=$3
    [ "$feature" = rich-bootstrap ] || exit 2
    zlib=$(realpath -e "$4"); bzip2=$(realpath -e "$5"); png=$(realpath -e "$6"); brotli=$(realpath -e "$7")
    bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
    cmp "$out/zlib-identity" "$png/share/libpng-zlib.identity"
    for pair in "bzip2:$bzip2" "libpng:$png" "brotli:$brotli"; do
        name=${pair%%:*}; root=${pair#*:}
        grep -Fx "$mode" "$root/share/$name-profile"
        (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
        grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$out/freetype-dependencies"
    done
fi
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
printf '%s\n' "$feature" > "$prefix/share/freetype-feature-profile"
cat > "$prefix/share/freetype-build-contract" <<'CONTRACT'
FreeType release 2.15.0; pkg-config 26.7.20 (libtool current:revision:age).
Prepared by the existing PS4KitFreeType.cmake portable source recipe.
CONTRACT
if [ "$feature" = rich-bootstrap ]; then
    printf '%s\n' 'Bootstrap only: external zlib/BZip2/PNG/Brotli; HarfBuzz disabled. Not a final runtime provider.' >> "$prefix/share/freetype-build-contract"
    cp "$out/zlib-identity" "$prefix/share/freetype-zlib.identity"
    cp "$out/freetype-dependencies" "$prefix/share/freetype-dependencies.sha256"
    zversion=$(sed -n 's/^version //p' "$out/zlib-identity")
    printf '%s\n' "Requires.private: zlib = $zversion, bzip2 = 1.0.8, libpng = 1.6.59, libbrotlidec = 1.2.1, libbrotlicommon = 1.2.1" 'Libs.private: -lm' >> "$prefix/lib/pkgconfig/freetype2.pc"
else
    printf '%s\n' 'Internal zlib; no external PNG/Brotli/bzip2/HarfBuzz enabled.' >> "$prefix/share/freetype-build-contract"
fi
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/freetype-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/freetype-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
if [ "$feature" = rich-bootstrap ]; then
    export PKG_CONFIG_LIBDIR="$PKG_CONFIG_LIBDIR:$zlib/lib/pkgconfig:$bzip2/lib/pkgconfig:$png/lib/pkgconfig:$brotli/lib/pkgconfig"
fi
pkg-config --exact-version=26.7.20 freetype2
test "$(pkg-config --variable=freetype_release freetype2)" = 2.15.0
pkg-config --static --cflags --libs freetype2
