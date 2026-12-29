#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || { echo "Usage : $0 MODE OUTPUT ZLIB_PREFIX" >&2; exit 2; }
mode=$1 out=$2 zlib=$3
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/libpng-1.6.59"; prefix="$out/prefix"
test ! -e "$prefix"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
zlibversion=$(sed -n 's/^version //p' "$out/zlib-identity")
# CMAKE_SYSTEM_NAME=Generic conserve le nom amont non-UNIX ; exporter un seul nom logique.
case "$mode" in
 host) archive="$out/build/libpng16.a";;
 debug|release) archive="$out/build/liblibpng16_static.a";;
 *) exit 2;;
esac
test -s "$archive"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/PNG" "$prefix/include/libpng16" "$prefix/share/licenses/libpng"
cp "$archive" "$prefix/lib/libpng16.a"
cp "$source/png.h" "$source/pngconf.h" "$out/build/pnglibconf.h" "$prefix/include/libpng16/"
cp "$source/LICENSE" "$source/LICENSES/"*.txt "$prefix/share/licenses/libpng/"
cp "$toolchain/libpng.lock.json" "$prefix/share/"
cp "$toolchain/PNGConfig.cmake" "$toolchain/PNGConfigVersion.cmake" "$prefix/lib/cmake/PNG/"
printf '%s\n' "$mode" > "$prefix/share/libpng-profile"
cp "$out/zlib-identity" "$prefix/share/libpng-zlib.identity"
cat > "$prefix/lib/pkgconfig/libpng16.pc" <<EOF
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include/libpng16
Name: libpng
Description: PNG codec static (PS4 Kit)
Version: 1.6.59
Libs: -L\${libdir} -lpng16
Requires.private: zlib = $zlibversion
Libs.private: -lm
Cflags: -I\${includedir}
EOF
cp "$prefix/lib/pkgconfig/libpng16.pc" "$prefix/lib/pkgconfig/libpng.pc"
# zlib est une dépendance, jamais embarquée dans cette archive.
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libpng16.a" > "$out/defined.txt"
if grep -E ' [TDB] (inflate.*|deflate.*|crc32.*|adler32.*|zlibVersion)$' "$out/defined.txt"; then
    echo "zlib dupliquée" >&2; exit 1
fi
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libpng16.a" | grep -E ' U (inflate|deflate)$'
(cd "$prefix"; find . -type f ! -path './share/libpng-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libpng-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=1.6.59 libpng
pkg-config --exact-version=1.6.59 libpng16
pkg-config --static --cflags --libs libpng
