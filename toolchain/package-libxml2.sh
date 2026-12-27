#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 3 ] || { echo "Usage : $0 MODE SDK OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 out=$3 prefix=$3/prefix source=$3/libxml2-2.15.4
toolchain=$(cd "$(dirname "$0")" && pwd)
if [ "$mode" = host ]; then
    zliblib=/usr/lib/x86_64-linux-gnu/libz.a; zlibinc=/usr/include
    zlibpc=/usr/lib/x86_64-linux-gnu/pkgconfig; zlibversion=1.3.1
else
    zliblib="$sdk/lib/libz.a"; zlibinc="$sdk/include"
    zlibpc="$sdk/lib/pkgconfig"; zlibversion=1.3
fi
test -s "$prefix/lib/libxml2.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses"
cp "$source/Copyright" "$prefix/share/licenses/libxml2-Copyright"
cp "$toolchain/libxml2-2.15.4-entropy.patch" "$toolchain/libxml2-2.15.4-explicit-catalog.patch" "$prefix/share/"
# Configuration amont importe des fournisseurs sans vérifier les empreintes.
# Le profil Kit impose zlib exact ; conserver les noms CMake publics.
for file in "$prefix/lib/cmake/libxml2/libxml2-export.cmake" "$prefix/lib/cmake/libxml2"/libxml2-export-*.cmake; do
    test -f "$file"; rm -- "$file"
done
cp "$toolchain/libxml2-config.cmake" "$toolchain/libxml2-config-version.cmake" "$prefix/lib/cmake/libxml2/"
pc="$prefix/lib/pkgconfig/libxml-2.0.pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' \
    -e "s/^Requires: zlib$/Requires: zlib = $zlibversion/" \
    -e '/^Libs:/ s/[[:space:]]*$/ -pthread/' -e '/^Cflags:/ s/[[:space:]]*$/ -pthread/' "$pc"
grep -Fx "Requires: zlib = $zlibversion" "$pc"
# Conserver xml2-config utile et relocalisé ; pkg-config/CMake verrouillent zlib.
python3 - "$prefix/bin/xml2-config" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
lines=s.splitlines()
matches=[i for i,line in enumerate(lines) if line.startswith("prefix=")]
if len(matches)!=1:
    raise SystemExit("xml2-config prefix inattendu")
lines[matches[0]]='prefix=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)'
p.write_text("\n".join(lines)+"\n")
PY
printf '%s\n' "$mode" > "$prefix/share/libxml2-profile"
sha256sum "$zliblib" "$zlibinc/zlib.h" | sed -E 's|  .*/|  |' > "$prefix/share/libxml2-zlib.sha256"
cat > "$prefix/share/libxml2-source.sha256" <<'PROVENANCE'
# https://download.gnome.org/sources/libxml2/2.15/libxml2-2.15.4.tar.xz
# SHA-256 officielle vérifiée, signature non vérifiée.
98087fd181d9070724f3fbc65c7377db03038eb92bd882374daff44940138821  libxml2-2.15.4.tar.xz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libxml2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libxml2-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=2.15.4 libxml-2.0
pkg-config --static --cflags --libs libxml-2.0
