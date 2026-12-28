#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
{ [ "$#" = 4 ] || [ "$#" = 5 ]; } || { echo "Usage : $0 MODE BUILD_OUTPUT BROTLI ZLIB [EXPAT]" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") br=$(realpath -e "$3") zlib=$(realpath -e "$4")
prefix="$out/prefix"
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/exiv2-b0859fc61fea5dedfc898aece6b15893ddf4314e"
feature=$(cat "$out/feature")
case "$feature" in
    base) test "$#" = 4;;
    rich)
        test "$#" = 5
        ep=$(realpath -e "$5")
        grep -Fx "$mode" "$ep/share/expat-profile"
        (cd "$ep"; sha256sum --quiet -c share/expat-artifacts.sha256)
        sha256sum "$ep/share/expat-artifacts.sha256" | cut -d' ' -f1 | cmp - "$out/expat-manifest"
        ;;
    *) exit 2;;
esac
grep -Fx "$mode" "$br/share/brotli-profile"
(cd "$br"; sha256sum --quiet -c share/brotli-artifacts.sha256)
sha256sum "$br/share/brotli-artifacts.sha256" | cut -d' ' -f1 | cmp - "$out/brotli-manifest"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
test -s "$prefix/lib/libexiv2.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
for macro in EXV_ENABLE_BMFF EXV_HAVE_BROTLI EXV_HAVE_ICONV; do grep -Fx "#define $macro" "$prefix/include/exiv2/exv_conf.h"; done
grep -Fx "/* #undef EXV_ENABLE_FILESYSTEM */" "$prefix/include/exiv2/exv_conf.h"
for macro in EXV_ENABLE_VIDEO EXV_HAVE_XMP_TOOLKIT; do
    if [ "$feature" = rich ]; then
        grep -Fx "#define $macro" "$prefix/include/exiv2/exv_conf.h"
    else
        grep -Fx "/* #undef $macro */" "$prefix/include/exiv2/exv_conf.h"
    fi
done
mkdir -p "$prefix/share/licenses/exiv2"
cp "$source/COPYING" "$source/LICENSE.txt" "$prefix/share/licenses/exiv2/"
cp "$toolchain/exiv2.lock.json" "$toolchain/exiv2-0.28.9-orbis.patch" "$prefix/share/"
cp "$out/zlib-identity" "$prefix/share/exiv2-zlib.identity"
cp "$out/brotli-manifest" "$prefix/share/exiv2-brotli-manifest.sha256"
printf '%s\n' "$mode" > "$prefix/share/exiv2-profile"
printf '%s\n' "$feature" > "$prefix/share/exiv2-feature-profile"
if [ "$feature" = rich ]; then
    cp "$source/doc/COPYING-XMPSDK" "$prefix/share/licenses/exiv2/"
    cp "$toolchain/exiv2-0.28.9-rich.patch" "$toolchain/exiv2-0.28.9-asf-metadata.patch" "$prefix/share/"
    cp "$out/expat-manifest" "$prefix/share/exiv2-expat-manifest.sha256"
    printf '%s\n' 'Static C++17; PNG, BMFF/JXL Brotli, iconv libc, lens data, XMP (bundled SDK, Expat 2.11.0, BanAllEntityUsage), video metadata. Web, filesystem, NLS, inih and tools disabled.' > "$prefix/share/exiv2-build-contract"
else
    printf '%s\n' 'Static C++17; PNG, BMFF/JXL Brotli, iconv libc, lens data. XMP, video, web, filesystem, NLS, inih and tools disabled.' > "$prefix/share/exiv2-build-contract"
fi
pc="$prefix/lib/pkgconfig/exiv2.pc"
cp "$out/build/exiv2.pc" "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/^Requires.private:.*/Requires.private: libbrotlidec = 1.2.1, libbrotlicommon = 1.2.1, zlib = 1.4/' "$pc"
if [ "$feature" = rich ]; then
    sed -i 's/^Requires.private:.*/&, expat = 2.11.0/' "$pc"
fi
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
