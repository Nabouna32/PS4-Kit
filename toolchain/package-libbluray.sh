#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 8 ] || [ "$#" = 12 ]; } || { echo "Usage : $0 MODE UDFREAD FREETYPE FONTCONFIG EXPAT LIBXML2 OUTPUT ZLIB_PREFIX [HB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 udf=$2 ft=$3 fc=$4 expat=$5 xml=$6 out=$7 prefix=$7/prefix zlib=$8
shift 8
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/libbluray-1.5.0"
test -s "$prefix/lib/libbluray.a"
for h in bluray.h bluray-version.h meta_data.h overlay.h; do test -s "$prefix/include/libbluray/$h"; done
source "$toolchain/libbluray-closure.sh"
libbluray_closure "$mode" "$udf" "$ft" "$fc" "$expat" "$xml" "$zlib" "$@"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libbluray.a" > "$out/defined.txt"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libbluray.a" > "$out/undefined.txt"
for symbol in bd_open_disc bd_open_stream bd_open_files bd_get_title_info bd_get_meta bd_read bd_seek bd_get_version; do
    grep -E " T $symbol$" "$out/defined.txt"
done
if grep -E ' U (dlopen|dlsym|dlclose|dladdr|getfsstat|getvfsstat)$' "$out/undefined.txt"; then exit 1; fi
for feature in HAVE_FONTCONFIG HAVE_FT2 HAVE_LIBXML2 HAVE_LIBUDFREAD; do
    grep -Fx "#define $feature 1" "$out/build/config.h"
done
pc="$prefix/lib/pkgconfig/libbluray.pc"
if [ -f "$prefix/libdata/pkgconfig/libbluray.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/libbluray.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
cp "$out/build/meson-private/libbluray.pc" "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
grep -E '^Requires: fontconfig, freetype2, libudfread >= +1.2.0, libxml-2.0 >= +2.6$' "$pc"
sed -i 's/^Requires:.*/Requires: fontconfig = 2.18.2, freetype2 = 26.7.20, libudfread = 1.2.0, libxml-2.0 = 2.15.4/' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/libbluray"
cp "$source/COPYING" "$prefix/share/licenses/libbluray-COPYING"
cp "$toolchain/libbluray-1.5.0-static-input.patch" "$toolchain/libbluray-1.5.0-private-gc.patch" "$prefix/share/"
cp "$toolchain/libblurayConfig.cmake" "$toolchain/libblurayConfigVersion.cmake" "$prefix/lib/cmake/libbluray/"
printf '%s\n' "$mode" > "$prefix/share/libbluray-profile"
printf '%s\n' "$fc_feature" > "$prefix/share/libbluray-feature-profile"
libbluray_manifest > "$prefix/share/libbluray-dependencies.sha256"
cat > "$prefix/share/libbluray-source.sha256" <<'PROVENANCE'
# https://download.videolan.org/videolan/libbluray/last/libbluray-1.5.0.tar.xz
# Signature GPG VideoLAN vérifiée : 65F7C6B4206BD057A7EB73787180713BE58D1ADC.
f676408e91a5d321abf8b8d4dfdae36205c297dab5c54c3ec519639025f474a2  libbluray-1.5.0.tar.xz
# Meson 1.12.1 source : SHA256 publié par PyPI.
ab0a6ca09f8ef70c564c8241fb5a23957886a0b53fb58412b5e07eaf07dba743  meson-1.12.1.tar.gz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libbluray-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libbluray-artifacts.sha256
)
