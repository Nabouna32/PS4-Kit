#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE BUILD_OUTPUT BROTLI ZLIB" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") br=$(realpath -e "$3") zlib=$(realpath -e "$4")
prefix="$out/prefix"
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/exiv2-b0859fc61fea5dedfc898aece6b15893ddf4314e"
grep -Fx "$mode" "$br/share/brotli-profile"
(cd "$br"; sha256sum --quiet -c share/brotli-artifacts.sha256)
sha256sum "$br/share/brotli-artifacts.sha256" | cut -d' ' -f1 | cmp - "$out/brotli-manifest"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
test -s "$prefix/lib/libexiv2.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
for feature in EXV_ENABLE_BMFF EXV_HAVE_BROTLI EXV_HAVE_ICONV; do grep -Fx "#define $feature" "$prefix/include/exiv2/exv_conf.h"; done
for feature in EXV_ENABLE_FILESYSTEM EXV_ENABLE_VIDEO EXV_HAVE_XMP_TOOLKIT; do grep -Fx "/* #undef $feature */" "$prefix/include/exiv2/exv_conf.h"; done
mkdir -p "$prefix/share/licenses/exiv2"
cp "$source/COPYING" "$source/LICENSE.txt" "$prefix/share/licenses/exiv2/"
cp "$toolchain/exiv2.lock.json" "$toolchain/exiv2-0.28.9-orbis.patch" "$prefix/share/"
cp "$out/zlib-identity" "$prefix/share/exiv2-zlib.identity"
cp "$out/brotli-manifest" "$prefix/share/exiv2-brotli-manifest.sha256"
printf '%s\n' "$mode" > "$prefix/share/exiv2-profile"
printf '%s\n' 'Static C++17; PNG, BMFF/JXL Brotli, iconv libc, lens data. XMP, video, web, filesystem, NLS, inih and tools disabled.' > "$prefix/share/exiv2-build-contract"
pc="$prefix/lib/pkgconfig/exiv2.pc"
cp "$out/build/exiv2.pc" "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/^Requires.private:.*/Requires.private: libbrotlidec = 1.2.1, libbrotlicommon = 1.2.1, zlib = 1.4/' "$pc"
cp "$toolchain/exiv2-profile.cmake" "$prefix/lib/cmake/exiv2/"
config="$prefix/lib/cmake/exiv2/exiv2Config.cmake"
cp "$out/build/src/exiv2Config.cmake" "$config"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/exiv2-profile.cmake")' "$config"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/exiv2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/exiv2-artifacts.sha256
)
