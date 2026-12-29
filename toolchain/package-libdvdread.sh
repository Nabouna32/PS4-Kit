#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE OUTPUT" >&2; exit 2; }
mode=$1 out=$2 prefix=$2/prefix source=$2/libdvdread-7.1.1
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libdvdread.a"
for h in dvd_reader.h ifo_read.h ifo_types.h version.h; do test -s "$prefix/include/dvdread/$h"; done
grep -Fx '#define DVDREAD_NO_CSS 1' "$out/build/config.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libdvdread.a" > "$out/defined.txt"
for symbol in DVDOpen DVDOpenStream DVDClose DVDOpenFile DVDReadBlocks DVDReadBytes DVDDiscID ifoOpen ifoClose; do
    grep -E " T $symbol$" "$out/defined.txt"
done
pc="$prefix/lib/pkgconfig/dvdread.pc"
if [ -f "$prefix/libdata/pkgconfig/dvdread.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/dvdread.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/dvdread"
cp "$source/COPYING" "$prefix/share/licenses/dvdread-COPYING"
cp "$toolchain/libdvdread-7.1.1-no-css.patch" "$prefix/share/"
cp "$toolchain/dvdreadConfig.cmake" "$toolchain/dvdreadConfigVersion.cmake" "$prefix/lib/cmake/dvdread/"
printf '%s\n' "$mode" > "$prefix/share/dvdread-profile"
cat > "$prefix/share/dvdread-source.sha256" <<'PROVENANCE'
# https://download.videolan.org/videolan/libdvdread/last/libdvdread-7.1.1.tar.xz
# Signature GPG VideoLAN vérifiée : 65F7C6B4206BD057A7EB73787180713BE58D1ADC.
a0d47876548bec806774bbf8dbf20bb19ba139464383156b32eb8e59915b90a9  libdvdread-7.1.1.tar.xz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/dvdread-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/dvdread-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=7.1.1 dvdread
pkg-config --static --cflags --libs dvdread
