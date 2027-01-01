#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE BUILD_OUTPUT UTFCPP ZLIB" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") utf=$(realpath -e "$3") zlib=$(realpath -e "$4")
prefix="$out/prefix"
toolchain=$(cd "$(dirname "$0")" && pwd)
(cd "$utf"; sha256sum --quiet -c share/utfcpp-artifacts.sha256)
sha256sum "$utf/share/utfcpp-artifacts.sha256" | cut -d' ' -f1 | cmp - "$out/utfcpp-manifest"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
test -s "$prefix/lib/libtag.a"
test -s "$prefix/lib/libtag_c.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses/taglib"
cp "$out/taglib-2.3.2"/COPYING.{LGPL,MPL} "$prefix/share/licenses/taglib/"
cp "$toolchain/taglib.lock.json" "$prefix/share/"
if [ "$mode" != host ]; then
    cp "$toolchain/taglib-orbis-diagnostics.patch" "$prefix/share/licenses/taglib/"
    grep -Ex '[0-9a-f]{64}' "$out/sdk-manifest.sha256" >/dev/null
    cp "$out/sdk-manifest.sha256" "$prefix/share/"
fi
cp "$out/zlib-identity" "$prefix/share/taglib-zlib.identity"
cp "$out/utfcpp-manifest" "$prefix/share/taglib-utfcpp-manifest.sha256"
printf '%s\n' "$mode" > "$prefix/share/taglib-profile"
for name in taglib taglib_c; do
    pc="$prefix/lib/pkgconfig/$name.pc"
    if [ "$name" = taglib_c ]; then cp "$out/build/bindings/c/taglib_c.pc" "$pc"; else cp "$out/build/taglib.pc" "$pc"; fi
    sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/^Requires.private: zlib$/Requires.private: zlib = 1.4/;s/^Requires: taglib$/Requires: taglib = 2.3.2/;s/^Cflags:.*/& -DTAGLIB_STATIC/' "$pc"
done
cp "$toolchain/taglib-profile.cmake" "$prefix/lib/cmake/taglib/"
config="$prefix/lib/cmake/taglib/taglib-config.cmake"
cp "$out/build/taglib-config.cmake" "$config"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/taglib-profile.cmake")' "$config"
cp "$toolchain/taglib-config.sh" "$prefix/bin/taglib-config"
chmod +x "$prefix/bin/taglib-config"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" "$prefix/bin" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/taglib-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/taglib-artifacts.sha256
)
