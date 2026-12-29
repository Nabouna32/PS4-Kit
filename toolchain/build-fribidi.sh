#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK ARCHIVE MESON_SCRIPT OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") meson=$(realpath -e "$4") out=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$meson" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice mesonver <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"],j["meson"])' "$toolchain/fribidi.lock.json")"
test "$(python3 "$meson" --version)" = "$mesonver"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/fribidi-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$src" < "$toolchain/fribidi-1.0.18-cross.patch"
# L'archive dist 1.0.18 contient encore les sorties Autotools Unicode14.
# Les includes entre guillemets prennent ces fichiers avant les vrais outputs Meson.
# Isoler uniquement les sept fichiers régénérés par gen.tab/meson.build.
mkdir "$out/stale-dist-tables"
for generated in fribidi-unicode-version.h bidi-type.tab.i joining-type.tab.i arabic-shaping.tab.i mirroring.tab.i brackets.tab.i brackets-type.tab.i; do
    test -f "$src/lib/$generated"
    mv "$src/lib/$generated" "$out/stale-dist-tables/"
done
test -f "$src/lib/arabic-misc.tab.i"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
args=()
case "$mode" in
 host)
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major}
    buildtype=release; tests=true; bin=true
    ;;
 debug|release)
    export PS4_KIT_MODE="$mode" CC=clang-${llvm_major}
    buildtype=$mode; tests=false; bin=false
    cat > "$out/cross.ini" <<CROSS
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
[properties]
needs_exe_wrapper = true
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'btver2'
endian = 'little'
CROSS
    args+=(--cross-file "$out/cross.ini")
    ;;
 *) exit 2;;
esac
python3 -B "$meson" setup "$out/build" "$src" "${args[@]}" --prefix "$out/prefix" --libdir lib \
    --wrap-mode=nodownload --default-library=static --buildtype="$buildtype" -Ddocs=false -Dtests="$tests" -Dbin="$bin" -Ddeprecated=true
python3 -B "$meson" compile -C "$out/build" -j "${JOBS:-2}"
if [ "$mode" = host ]; then
    # Conformance et parcours ordinaires publiés amont ; pas de fuzzer ni stress de profondeur.
    python3 -B "$meson" test -C "$out/build" --no-rebuild --print-errorlogs \
      CapRTL_explicit CapRTL_implicit CapRTL_isolate ISO8859-8_hebrew UTF-8_persian UTF-8_reordernsm reorder-nsm par-direction BidiTest BidiCharacterTest
    # Installer uniquement le fournisseur, les programmes natifs restent dans build.
    python3 -B "$meson" install -C "$out/build" --no-rebuild --tags devel
else
    python3 -B "$meson" install -C "$out/build" --no-rebuild
fi
test -s "$out/prefix/lib/libfribidi.a"
