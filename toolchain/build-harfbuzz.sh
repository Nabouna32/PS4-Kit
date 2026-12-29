#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 10 ] || { echo "Usage : $0 MODE SDK ARCHIVE MESON FT_BOOTSTRAP ZLIB BZIP2 PNG BROTLI OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") meson=$(realpath -e "$4") ft=$(realpath -e "$5") zlib=$(realpath -e "$6")
bzip2=$(realpath -e "$7") png=$(realpath -e "$8") brotli=$(realpath -e "$9") out=${10}
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$meson" "$ft" "$zlib" "$bzip2" "$png" "$brotli" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2
done
test ! -e "$out"
read -r version sha notice mesonver <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"],j["meson"])' "$toolchain/harfbuzz.lock.json")"
test "$(python3 "$meson" --version)" = "$mesonver"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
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
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
source="$out/harfbuzz-$version"
printf '%s  %s\n' "$notice" "$source/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$ft/lib/pkgconfig:$zlib/lib/pkgconfig:$bzip2/lib/pkgconfig:$png/lib/pkgconfig:$brotli/lib/pkgconfig"
pkg-config --exact-version=26.7.20 freetype2
test "$(realpath "$(pkg-config --path freetype2)")" = "$ft/lib/pkgconfig/freetype2.pc"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    buildtype=release
else
    test "$zlib" = "$(realpath -e "$sdk")"
    export PS4_KIT_MODE="$mode"
    buildtype="$mode"
    cat >"$out/orbis.ini" <<EOF
[binaries]
c = '$sdk/bin/ps4-kit-cc'
cpp = '$sdk/bin/ps4-kit-c++'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
pkg-config = '/usr/bin/pkg-config'
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'btver2'
endian = 'little'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = ['$ft/lib/pkgconfig', '$zlib/lib/pkgconfig', '$bzip2/lib/pkgconfig', '$png/lib/pkgconfig', '$brotli/lib/pkgconfig']
EOF
    args+=(--cross-file "$out/orbis.ini")
fi
python3 -B "$meson" setup "$out/build" "$source" "${args[@]}" --prefix "$out/prefix" --libdir lib \
    --wrap-mode=nodownload --default-library=static --buildtype="$buildtype" -Dprefer_static=true \
    -Dfreetype=enabled -Dpng=enabled -Dzlib=enabled -Dvector=enabled -Draster=enabled -Dsubset=enabled \
    -Dgpu=disabled -Dgpu_demo=disabled -Dglib=disabled -Dgobject=disabled -Dcairo=disabled -Dchafa=disabled \
    -Dicu=disabled -Dgraphite=disabled -Dgraphite2=disabled -Dfontations=disabled -Dharfrust=disabled \
    -Dkbts=disabled -Dwasm=disabled -Dtests=disabled -Dutilities=disabled -Ddocs=disabled -Dintrospection=disabled
python3 -B "$meson" compile -C "$out/build" -j "${JOBS:-2}"
python3 -B "$meson" install -C "$out/build"
for name in harfbuzz harfbuzz-vector harfbuzz-raster harfbuzz-subset; do test -s "$out/prefix/lib/lib$name.a"; done
grep -Fx '#define HAVE_FREETYPE 1' "$out/build/config.h"
