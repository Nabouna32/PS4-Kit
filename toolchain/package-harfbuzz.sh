#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 7 ] || { echo "Usage : $0 MODE BUILD_OUTPUT FT_BOOTSTRAP ZLIB BZIP2 PNG BROTLI" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") ft=$(realpath -e "$3") zlib=$(realpath -e "$4") bzip2=$(realpath -e "$5") png=$(realpath -e "$6") brotli=$(realpath -e "$7")
prefix="$out/prefix"
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$ft/share/freetype-profile"
grep -Fx rich-bootstrap "$ft/share/freetype-feature-profile"
(cd "$ft"; sha256sum --quiet -c share/freetype-artifacts.sha256)
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$ft/share/freetype-zlib.identity"
cmp "$ft/share/freetype-zlib.identity" "$png/share/libpng-zlib.identity"
for pair in "bzip2:$bzip2" "libpng:$png" "brotli:$brotli"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$ft/share/freetype-dependencies.sha256"
done
for macro in HAVE_FREETYPE HAVE_PNG HAVE_ZLIB; do grep -Fx "#define $macro 1" "$out/build/config.h"; done
for module in harfbuzz harfbuzz-vector harfbuzz-raster harfbuzz-subset; do test -s "$prefix/lib/lib$module.a"; done
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/harfbuzz"
# FreeBSD Meson layout : normaliser les quatre fichiers et retirer l'ancien répertoire vide.
for module in harfbuzz harfbuzz-vector harfbuzz-raster harfbuzz-subset; do
    if [ -f "$prefix/libdata/pkgconfig/$module.pc" ]; then
        mv "$prefix/libdata/pkgconfig/$module.pc" "$prefix/lib/pkgconfig/$module.pc"
    fi
    cp "$out/build/meson-private/$module.pc" "$prefix/lib/pkgconfig/$module.pc"
    sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/freetype2 >=  *20.0.14/freetype2 = 26.7.20/;s/\bzlib\b/zlib = 1.4/;s/\blibpng\b/libpng = 1.6.59/' "$prefix/lib/pkgconfig/$module.pc"
done
if [ -d "$prefix/libdata/pkgconfig" ]; then rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"; fi
cp "$toolchain/harfbuzz-config.cmake" "$toolchain/harfbuzz-config-version.cmake" "$prefix/lib/cmake/harfbuzz/"
cp "$toolchain/harfbuzz.lock.json" "$out/harfbuzz-15.2.0/COPYING" "$prefix/share/"
mkdir -p "$prefix/share/licenses/harfbuzz/ms-use"
cp "$out/harfbuzz-15.2.0/src/ms-use/COPYING" "$prefix/share/licenses/harfbuzz/ms-use/"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
printf '%s\n' "$mode" > "$prefix/share/harfbuzz-profile"
printf '%s\n' ft-bootstrap-build > "$prefix/share/harfbuzz-feature-profile"
sha256sum "$ft/share/freetype-artifacts.sha256" | cut -d' ' -f1 > "$prefix/share/harfbuzz-ft-bootstrap.sha256"
python3 -B "$toolchain/freetype-header-identity.py" "$ft/include/freetype2" > "$prefix/share/harfbuzz-ft-headers.sha256"
cp "$ft/share/freetype-zlib.identity" "$prefix/share/harfbuzz-zlib.identity"
cp "$ft/share/freetype-dependencies.sha256" "$prefix/share/harfbuzz-dependencies.sha256"
printf '%s\n' 'HarfBuzz 15.2.0 core, subset, vector and CPU raster. FreeType rich-bootstrap build only; no final runtime claim.' > "$prefix/share/harfbuzz-build-contract"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/harfbuzz-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/harfbuzz-artifacts.sha256
)
