#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK LIBXML2 OUTPUT ZLIB_PREFIX" >&2; exit 2; }
mode=$1 sdk=$2 xml=$3 out=$4 prefix=$4/prefix source=$4/libxslt-1.1.45
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$xml/share/libxml2-profile"
(cd "$xml"; sha256sum --quiet -c share/libxml2-artifacts.sha256)
test -s "$xml/share/libxml2-2.15.4-explicit-catalog.patch"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$5" | cmp - "$xml/share/libxml2-zlib.identity"
for archive in xslt exslt; do test -s "$prefix/lib/lib$archive.a"; done
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses"
cp "$source/Copyright" "$prefix/share/licenses/libxslt-Copyright"
cp "$toolchain/libxslt-1.1.45-explicit-io.patch" "$prefix/share/"
config="$prefix/lib/cmake/libxslt-1.1.45"
for file in "$config/libxslt-export.cmake" "$config"/libxslt-export-*.cmake; do
    test -f "$file"; rm -- "$file"
done
cp "$toolchain/libxslt-config.cmake" "$toolchain/libxslt-config-version.cmake" "$config/"
for pc in "$prefix/lib/pkgconfig/libxslt.pc" "$prefix/lib/pkgconfig/libexslt.pc"; do
    sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
        -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' \
        -e 's/^Requires: libxml-2.0$/Requires: libxml-2.0 = 2.15.4/' \
        -e 's/^Requires: libxml-2.0, libxslt$/Requires: libxml-2.0 = 2.15.4, libxslt = 1.1.45/' \
        -e '/^Libs:/ s/[[:space:]]*$/ -pthread/' -e '/^Cflags:/ s/[[:space:]]*$/ -pthread/' "$pc"
done
grep -Fx 'Requires: libxml-2.0 = 2.15.4' "$prefix/lib/pkgconfig/libxslt.pc"
grep -Fx 'Requires: libxml-2.0 = 2.15.4, libxslt = 1.1.45' "$prefix/lib/pkgconfig/libexslt.pc"
cp "$toolchain/xslt-config" "$prefix/bin/xslt-config"
chmod +x "$prefix/bin/xslt-config"
cp "$toolchain/xsltConf.sh" "$prefix/lib/xsltConf.sh"
printf '%s\n' "$mode" > "$prefix/share/libxslt-profile"
printf '%s  libxml2-artifacts.sha256\n' "$(sha256sum "$xml/share/libxml2-artifacts.sha256" | cut -d' ' -f1)" > "$prefix/share/libxslt-libxml2.sha256"
cat > "$prefix/share/libxslt-source.sha256" <<'PROVENANCE'
# https://download.gnome.org/sources/libxslt/1.1/libxslt-1.1.45.tar.xz
# SHA-256 officielle vérifiée, signature non vérifiée.
9acfe68419c4d06a45c550321b3212762d92f41465062ca4ea19e632ee5d216e  libxslt-1.1.45.tar.xz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libxslt-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libxslt-artifacts.sha256
)
