#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 10 ] || [ "$#" = 11 ] || [ "$#" = 14 ] || [ "$#" = 15 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE MESON_SCRIPT UDFREAD FREETYPE FONTCONFIG EXPAT LIBXML2 OUTPUT [HOST_ZLIB_PREFIX] [HB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 meson=$4 udf=$5 ft=$6 fc=$7 expat=$8 xml=$9 out=${10}
shift 10
case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    { [ "$#" = 1 ] || [ "$#" = 5 ]; } || exit 2
    zlib=$(realpath -e "$1")
    shift
else
    { [ "$#" = 0 ] || [ "$#" = 4 ]; } || exit 2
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
source "$toolchain/libbluray-closure.sh"
libbluray_closure "$mode" "$udf" "$ft" "$fc" "$expat" "$xml" "$zlib" "$@"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=release
else
    export PS4_KIT_MODE="$mode"
    build_type="$mode"
fi
zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include/zlib.h"; zlibpc="$zlib/lib/pkgconfig"
identity=$(bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib")
printf '%s\n' "$identity" | cmp - "$xml/share/libxml2-zlib.identity"
zlibversion=$(sed -n 's/^version //p' <<< "$identity")
export PKG_CONFIG_LIBDIR="$bluray_pc_path"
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
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libbluray-1.5.0-private-gc.patch"
if [ "$mode" != host ]; then
    pc_list=$(python3 -B -c 'import sys; print(repr(sys.argv[1:]))' "${bluray_pkg_dirs[@]}")
    cat > "$out/cross.ini" <<CROSS
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
pkg-config = '/usr/bin/pkg-config'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = $pc_list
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
    -Ddefault_library=static -Dprefer_static=true -Db_lto=false -Dbdj_jar=disabled -Denable_docs=false -Denable_tools=false \
    -Denable_devtools=false -Denable_examples=false -Dembed_udfread=false \
    -Dfontconfig=enabled -Dfreetype=enabled -Dlibxml2=enabled
python3 "$meson" compile -C "$out/build" -j "${JOBS:-2}"
python3 "$meson" install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libbluray.a"
for feature in HAVE_FONTCONFIG HAVE_FT2 HAVE_LIBXML2 HAVE_LIBUDFREAD; do
    grep -Fx "#define $feature 1" "$out/build/config.h"
done
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libbluray.a" > "$out/undefined.txt"
if grep -E ' U (dlopen|dlsym|dlclose|dladdr|getfsstat|getvfsstat)$' "$out/undefined.txt"; then exit 1; fi
printf 'Préfixe de travail libbluray : %s\n' "$prefix"
