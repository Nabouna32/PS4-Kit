#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE OUTPUT" >&2; exit 2; }
mode=$1 out=$2 prefix=$2/prefix source=$2/libudfread-1.2.0
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libudfread.a"
for h in udfread.h blockinput.h udfread-version.h; do test -s "$prefix/include/udfread/$h"; done
grep -Fx '#define HAVE_PTHREAD_H 1' "$out/build/config.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libudfread.a" > "$out/defined.txt"
for symbol in udfread_init udfread_open udfread_open_input udfread_close udfread_file_read udfread_file_seek udfread_read_blocks udfread_get_version; do
    grep -E " T $symbol$" "$out/defined.txt"
done
pc="$prefix/lib/pkgconfig/libudfread.pc"
if [ -f "$prefix/libdata/pkgconfig/libudfread.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/libudfread.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/libudfread"
cp "$source/COPYING" "$prefix/share/licenses/libudfread-COPYING"
cp "$toolchain/libudfread-1.2.0-version-cxx.patch" "$prefix/share/"
cp "$toolchain/libudfreadConfig.cmake" "$toolchain/libudfreadConfigVersion.cmake" "$prefix/lib/cmake/libudfread/"
printf '%s\n' "$mode" > "$prefix/share/libudfread-profile"
cat > "$prefix/share/libudfread-source.sha256" <<'PROVENANCE'
# https://download.videolan.org/pub/videolan/libudfread/1.2.0/libudfread-1.2.0.tar.xz
# SHA-512 publiée vérifiée, aucune signature publiée constatée.
bb477cbd4cfbfc7787d9d05b71ee5e70430f5cfebf1297497f7e83547958050f  libudfread-1.2.0.tar.xz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libudfread-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libudfread-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.2.0 libudfread
pkg-config --static --cflags --libs libudfread
