#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test -s "$prefix/lib/liblzo2.a"
mkdir -p "$prefix/share/licenses/lzo" "$prefix/lib/cmake/lzo"
cp "$out/lzo-2.10/COPYING" "$out/lzo-2.10/AUTHORS" "$prefix/share/licenses/lzo/"
cp "$toolchain/lzo.lock.json" "$toolchain/lzo-2.10-upstream-product.patch" "$toolchain/lzo-2.10-cmake-profile.patch" "$prefix/share/"
cp "$toolchain/lzo-config.cmake" "$toolchain/lzo-config-version.cmake" "$prefix/lib/cmake/lzo/"
printf '%s\n' "$mode" >"$prefix/share/lzo-profile"
printf '%s\n' 'LZO 2.10 static PIC GPL-2.0-or-later with official LZO1F product patch; no programs or documentation installed beyond license/notices.' >"$prefix/share/lzo-build-contract"
pc="$prefix/lib/pkgconfig/lzo2.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s|^exec_prefix=.*$|exec_prefix=${prefix}|;s|^includedir=.*$|includedir=${prefix}/include|;s|^libdir=.*$|libdir=${prefix}/lib|;s|^Cflags:.*$|Cflags: -I${includedir} -I${includedir}/lzo|' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test ! -d bin && test ! -d libexec
 find . -type f ! -path './share/lzo-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/lzo-artifacts.sha256)
