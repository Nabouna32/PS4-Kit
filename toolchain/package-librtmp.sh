#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK OPENSSL OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 ssl=$3 out=$4 prefix=$4/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$ssl/share/openssl-profile"
(cd "$ssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
if [ "$mode" = host ]; then
    zlibpc=/usr/lib/x86_64-linux-gnu/pkgconfig; zlibversion=1.3.1
    zliblib=/usr/lib/x86_64-linux-gnu/libz.a; zlibinc=/usr/include
    private='-pthread -lm -ldl'
else
    zlibpc="$sdk/lib/pkgconfig"; zlibversion=1.3
    zliblib="$sdk/lib/libz.a"; zlibinc="$sdk/include"
    private='-pthread -lm -lSceNet'
fi
test -s "$prefix/lib/librtmp.a"
grep -Fx '#define NO_CRYPTO' "$prefix/include/librtmp/rtmp.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/librtmp"
cp "$out/source/COPYING" "$prefix/share/licenses/rtmpdump-COPYING"
cp "$out/source/librtmp/COPYING" "$prefix/share/licenses/librtmp-COPYING"
cp "$toolchain/librtmp-2.6-client-profile.patch" "$prefix/share/"
cp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
cp "$toolchain/librtmp-config.cmake" "$toolchain/librtmp-config-version.cmake" "$prefix/lib/cmake/librtmp/"
pc="$prefix/lib/pkgconfig/librtmp.pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^incdir=.*$|incdir=${prefix}/include|' \
    -e 's/^Version: v2.6$/Version: 2.6/' -e '/^Requires:/d' -e '/^Libs:/d' -e '/^Libs.private:/d' "$pc"
printf '%s\n' 'Libs: -L${libdir} -lrtmp' "Requires.private: openssl = 3.5.10, zlib = $zlibversion" "Libs.private: $private" >> "$pc"
printf '%s\n' "$mode" > "$prefix/share/rtmp-profile"
printf '%s  openssl-artifacts.sha256\n' "$(sha256sum "$ssl/share/openssl-artifacts.sha256" | cut -d' ' -f1)" > "$prefix/share/rtmp-openssl.sha256"
sha256sum "$zliblib" "$zlibinc/zlib.h" | sed -E 's|  .*/|  |' > "$prefix/share/rtmp-zlib.sha256"
cat > "$prefix/share/rtmp-source.sha256" <<'PROVENANCE'
# https://git.ffmpeg.org/rtmpdump.git : tag annoté v2.6 ac15ca4886752fc1937c7f2b45398d573edf2af8 (signature non constatée)
# Commit 138fdb258d9fc26f1843fd1b891180416c9dc575, git -c tar.umask=0002 archive --format=tar.
0cba5d49d41b5e35a34ea8230124ed853eeeac19091d17a4188a47c31a17d352  rtmpdump-2.6.tar
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/rtmp-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/rtmp-artifacts.sha256
)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ssl/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=2.6 librtmp
pkg-config --static --cflags --libs librtmp
