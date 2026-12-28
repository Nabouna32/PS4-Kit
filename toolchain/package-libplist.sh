#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$prefix/share/licenses/libplist" "$prefix/lib/cmake/libplist"
cp "$out/libplist-2.9.1/COPYING" "$out/libplist-2.9.1/COPYING.LESSER" "$prefix/share/licenses/libplist/"
cp "$toolchain/libplist.lock.json" "$toolchain/libplist-2.9.1-entropy.patch" "$prefix/share/"
cp "$toolchain/libplistConfig.cmake" "$toolchain/libplistConfigVersion.cmake" "$prefix/lib/cmake/libplist/"
printf '%s\n' "$mode" > "$prefix/share/libplist-profile"
for name in libplist-2.0 libplist++-2.0; do
 pc="$prefix/lib/pkgconfig/$name.pc"
 sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^Cflags:.*$|Cflags: -I${includedir} -DLIBPLIST_STATIC|' "$pc"
 grep -Fx 'Version: 2.9.1' "$pc"
done
printf 'Libs.private: -lm\n' >> "$prefix/lib/pkgconfig/libplist-2.0.pc"
sed -i 's|^Requires.private:.*|Requires.private: libplist-2.0 = 2.9.1|' "$prefix/lib/pkgconfig/libplist++-2.0.pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" "$prefix/share/unofficial-libplist" || true)"
(
 cd "$prefix"
 test ! -d bin
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libplist-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libplist-artifacts.sha256
)
