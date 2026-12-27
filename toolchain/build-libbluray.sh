#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
{ [ "$#" = 10 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE MESON_SCRIPT UDFREAD FREETYPE FONTCONFIG EXPAT LIBXML2 OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 meson=$4 udf=$5 ft=$6 fc=$7 expat=$8 xml=$9 out=${10}
case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 11 ] || exit 2
    zlib=$(realpath -e "${11}")
else
    [ "$#" = 10 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$meson" "$udf" "$ft" "$fc" "$expat" "$xml" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
test "$(python3 "$meson" --version)" = 1.12.1
for pair in "libudfread:$udf" "freetype:$ft" "fontconfig:$fc" "expat:$expat" "libxml2:$xml"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
done
for pair in "freetype:$ft" "expat:$expat"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$fc/share/fontconfig-dependencies.sha256"
done
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-22 CXX=clang++-22
    build_type=release
else
    export PS4_KIT_MODE="$mode"
    build_type="$mode"
fi
zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include/zlib.h"; zlibpc="$zlib/lib/pkgconfig"
identity=$(bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib")
printf '%s\n' "$identity" | cmp - "$xml/share/libxml2-zlib.identity"
zlibversion=$(sed -n 's/^version //p' <<< "$identity")
export PKG_CONFIG_LIBDIR="$udf/lib/pkgconfig:$ft/lib/pkgconfig:$fc/lib/pkgconfig:$expat/lib/pkgconfig:$xml/lib/pkgconfig:$zlibpc"
for pair in "libudfread:1.2.0" "freetype2:26.7.20" "fontconfig:2.18.2" "expat:2.11.0" "libxml-2.0:2.15.4" "zlib:$zlibversion"; do
    pkg-config --exact-version="${pair#*:}" "${pair%%:*}"
done
for pair in "libudfread:$udf/lib/pkgconfig" "freetype2:$ft/lib/pkgconfig" "fontconfig:$fc/lib/pkgconfig" "expat:$expat/lib/pkgconfig" "libxml-2.0:$xml/lib/pkgconfig" "zlib:$zlibpc"; do
    name=${pair%%:*}; pcdir=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$pcdir/$name.pc")"
done
printf '%s  %s\n' f676408e91a5d321abf8b8d4dfdae36205c297dab5c54c3ec519639025f474a2 "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libbluray-1.5.0"
prefix="$out/prefix"
printf '%s  %s\n' b3aa400aca6d2ba1f0bd03bd98d03d1fe7489a3bbb26969d72016360af8a5c9d "$source/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libbluray-1.5.0-static-input.patch"
if [ "$mode" != host ]; then
    cat > "$out/cross.ini" <<CROSS
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-22'
strip = 'llvm-strip-22'
pkg-config = '/usr/bin/pkg-config'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = ['$udf/lib/pkgconfig', '$ft/lib/pkgconfig', '$fc/lib/pkgconfig', '$expat/lib/pkgconfig', '$xml/lib/pkgconfig', '$zlibpc']
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
CROSS
    args+=(--cross-file "$out/cross.ini")
fi
python3 "$meson" setup "$out/build" "$source" --prefix "$prefix" --libdir lib --includedir include \
    "${args[@]}" --buildtype "$build_type" --wrap-mode=nofallback \
    -Ddefault_library=static -Db_lto=false -Dbdj_jar=disabled -Denable_docs=false -Denable_tools=false \
    -Denable_devtools=false -Denable_examples=false -Dembed_udfread=false \
    -Dfontconfig=enabled -Dfreetype=enabled -Dlibxml2=enabled
python3 "$meson" compile -C "$out/build" -j "${JOBS:-2}"
python3 "$meson" install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libbluray.a"
for feature in HAVE_FONTCONFIG HAVE_FT2 HAVE_LIBXML2 HAVE_LIBUDFREAD; do
    grep -Fx "#define $feature 1" "$out/build/config.h"
done
llvm-nm-22 --undefined-only "$prefix/lib/libbluray.a" > "$out/undefined.txt"
if grep -E ' U (dlopen|dlsym|dlclose|dladdr|getfsstat|getvfsstat)$' "$out/undefined.txt"; then exit 1; fi
printf 'Préfixe de travail libbluray : %s\n' "$prefix"
