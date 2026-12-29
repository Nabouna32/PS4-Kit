#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 4 ] || [ "$#" = 9 ]; } || { echo "Usage : $0 MODE FREETYPE EXPAT OUTPUT [HB ZLIB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 ft=$2 expat=$3 out=$4 prefix=$4/prefix
shift 4
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/fontconfig-a4e25ec391d417e4bca052fbfa5cd7ce5f7fd39e"
test -s "$prefix/lib/libfontconfig.a"
for h in fontconfig.h fcfreetype.h fcprivate.h; do test -s "$prefix/include/fontconfig/$h"; done
source "$toolchain/fontconfig-closure.sh"
fontconfig_closure "$mode" "$ft" "$expat" "$@"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libfontconfig.a" > "$out/defined.txt"
for symbol in FcGetVersion FcConfigCreate FcConfigParseAndLoadFromMemory FcConfigBuildFonts FcFontMatch FcDirCacheRead; do
    grep -E " T $symbol$" "$out/defined.txt"
done
# Aucun ensemble de règles activé implicitement : conserver les modèles, pas les liens.
while IFS= read -r -d '' link; do
    [[ "$link" = "$prefix/etc/fonts/conf.d/"* && "$(realpath "$link")" = "$prefix/share/fontconfig/conf.avail/"* ]]
    rm -- "$link"
done < <(find "$prefix" -type l -print0)
printf '%s\n' 'Aucun modèle activé automatiquement. Configuration et chemins explicites par application.' > "$prefix/etc/fonts/conf.d/README"
pc="$prefix/lib/pkgconfig/fontconfig.pc"
if [ -f "$prefix/libdata/pkgconfig/fontconfig.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/fontconfig.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
cp "$out/build/meson-private/fontconfig.pc" "$pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^sysconfdir=.*$|sysconfdir=${prefix}/etc|' \
    -e 's|^localstatedir=.*$|localstatedir=${prefix}/var|' -e 's|^confdir=.*$|confdir=${sysconfdir}/fonts|' \
    -e 's|^cachedir=.*$|cachedir=${localstatedir}/cache/fontconfig|' "$pc"
grep -E '^Requires: freetype2 >= +21.0.15, expat$' "$pc"
sed -i 's/^Requires:.*/Requires: freetype2 = 26.7.20, expat = 2.11.0/' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/Fontconfig"
cp "$source/COPYING" "$prefix/share/licenses/fontconfig-COPYING"
cp "$toolchain"/fontconfig-2.18.2-*.patch "$prefix/share/"
cp "$toolchain/FontconfigConfig.cmake" "$toolchain/FontconfigConfigVersion.cmake" "$prefix/lib/cmake/Fontconfig/"
printf '%s\n' "$mode" > "$prefix/share/fontconfig-profile"
printf '%s\n' "$fc_feature" > "$prefix/share/fontconfig-feature-profile"
fontconfig_manifest > "$prefix/share/fontconfig-dependencies.sha256"
cat > "$prefix/share/fontconfig-source.sha256" <<'PROVENANCE'
# https://github.com/fontconfig/fontconfig/archive/a4e25ec391d417e4bca052fbfa5cd7ce5f7fd39e.tar.gz
# Tag 2.18.2 : 17ffce3e3fcf00182e3c288e99f97958caf1c88f ; signature non vérifiée.
658937378798af476cac8afe4a2e9ca85c34c5e4279d2f06187be59f67d011ba  fontconfig-2.18.2-a4e25ec.tar.gz
# Meson 1.12.1 source : SHA256 publié par PyPI.
ab0a6ca09f8ef70c564c8241fb5a23957886a0b53fb58412b5e07eaf07dba743  meson-1.12.1.tar.gz
PROVENANCE
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/fontconfig-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/fontconfig-artifacts.sha256
)
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$fc_pc_path"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=2.18.2 fontconfig
pkg-config --static --cflags --libs fontconfig
