#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || { echo "Usage : $0 MODE DVDREAD OUTPUT" >&2; exit 2; }
mode=$1 dvdread=$2 out=$3 prefix=$3/prefix source=$3/libdvdnav-7.0.0
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libdvdnav.a"
for h in dvdnav.h dvdnav_events.h version.h; do test -s "$prefix/include/dvdnav/$h"; done
grep -Fx "$mode" "$dvdread/share/dvdread-profile"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libdvdnav.a" > "$out/defined.txt"
for symbol in dvdnav_open_files dvdnav_open dvdnav_open_stream dvdnav_close dvdnav_reset dvdnav_get_next_block dvdnav_title_play dvdnav_version; do
    grep -E " T $symbol$" "$out/defined.txt"
done
pc="$prefix/lib/pkgconfig/dvdnav.pc"
if [ -f "$prefix/libdata/pkgconfig/dvdnav.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/dvdnav.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
grep -Fx 'Requires: dvdread >= 6.0.0' "$pc"
sed -i 's/^Requires: dvdread >= 6.0.0$/Requires: dvdread = 7.1.1/' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/dvdnav"
cp "$source/COPYING" "$prefix/share/licenses/dvdnav-COPYING"
cp "$toolchain/libdvdnav-7.0.0-stream-input.patch" "$toolchain/libdvdnav-7.0.0-filesystem.patch" "$prefix/share/"
cp "$toolchain/dvdnavConfig.cmake" "$toolchain/dvdnavConfigVersion.cmake" "$prefix/lib/cmake/dvdnav/"
printf '%s\n' "$mode" > "$prefix/share/dvdnav-profile"
printf '%s  dvdread-artifacts.sha256\n' "$(sha256sum "$dvdread/share/dvdread-artifacts.sha256" | cut -d' ' -f1)" > "$prefix/share/dvdnav-dvdread.sha256"

cat > "$prefix/share/dvdnav-source.sha256" <<'PROVENANCE'
# https://download.videolan.org/videolan/libdvdnav/last/libdvdnav-7.0.0.tar.xz
# Signature GPG VideoLAN vérifiée : 65F7C6B4206BD057A7EB73787180713BE58D1ADC.
a2a18f5ad36d133c74bf9106b6445806fa253b09141a46392550394b647b221e  libdvdnav-7.0.0.tar.xz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/dvdnav-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/dvdnav-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$dvdread/lib/pkgconfig"
pkg-config --exact-version=7.0.0 dvdnav
pkg-config --static --cflags --libs dvdnav
