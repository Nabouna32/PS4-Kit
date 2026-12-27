#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 8 ] || { echo "Usage : $0 MODE UDFREAD FREETYPE FONTCONFIG EXPAT LIBXML2 OUTPUT ZLIB_PREFIX" >&2; exit 2; }
mode=$1 udf=$2 ft=$3 fc=$4 expat=$5 xml=$6 out=$7 prefix=$7/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/libbluray-1.5.0"
test -s "$prefix/lib/libbluray.a"
for h in bluray.h bluray-version.h meta_data.h overlay.h; do test -s "$prefix/include/libbluray/$h"; done
for pair in "libudfread:$udf" "freetype:$ft" "fontconfig:$fc" "expat:$expat" "libxml2:$xml"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
done
bash "$toolchain/check-zlib-provider.sh" "$mode" "$8" | cmp - "$xml/share/libxml2-zlib.identity"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-22 --defined-only "$prefix/lib/libbluray.a" > "$out/defined.txt"
llvm-nm-22 --undefined-only "$prefix/lib/libbluray.a" > "$out/undefined.txt"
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
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
grep -E '^Requires: fontconfig, freetype2, libudfread >= +1.2.0, libxml-2.0 >= +2.6$' "$pc"
sed -i 's/^Requires:.*/Requires: fontconfig = 2.18.2, freetype2 = 26.7.20, libudfread = 1.2.0, libxml-2.0 = 2.15.4/' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/libbluray"
cp "$source/COPYING" "$prefix/share/licenses/libbluray-COPYING"
cp "$toolchain/libbluray-1.5.0-static-input.patch" "$prefix/share/"
cp "$toolchain/libblurayConfig.cmake" "$toolchain/libblurayConfigVersion.cmake" "$prefix/lib/cmake/libbluray/"
printf '%s\n' "$mode" > "$prefix/share/libbluray-profile"
for pair in "libudfread:$udf" "freetype:$ft" "fontconfig:$fc" "expat:$expat" "libxml2:$xml"; do
    name=${pair%%:*}; root=${pair#*:}
    printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
done > "$prefix/share/libbluray-dependencies.sha256"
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
