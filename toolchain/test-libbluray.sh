#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 13 ] || [ "$#" = 17 ]; } || { echo "Usage : $0 MODE SDK PREFIX UDFREAD FREETYPE FONTCONFIG EXPAT LIBXML2 CREATE_FSELF [FFMPEG TSMUXER GENISOIMAGE HOST_ZLIB_PREFIX] [HB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 udf=$4 ft=$5 fc=$6 expat=$7 xml=$8 fself=$9
shift 9
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libbluray-profile"
(cd "$prefix"; sha256sum --quiet -c share/libbluray-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
if [ "$mode" = host ]; then
    { [ "$#" = 4 ] || [ "$#" = 8 ]; } || exit 2
    ffmpeg=$1 muxer=$2 generator=$3
    zlib=$(realpath -e "$4")
    shift 4
else
    { [ "$#" = 0 ] || [ "$#" = 4 ]; } || exit 2
    zlib=$(realpath -e "$sdk")
fi
source "$toolchain/libbluray-closure.sh"
libbluray_closure "$mode" "$udf" "$ft" "$fc" "$expat" "$xml" "$zlib" "$@"
if [ -f "$prefix/share/libbluray-feature-profile" ]; then
    grep -Fx "$fc_feature" "$prefix/share/libbluray-feature-profile"
else
    test "$fc_feature" = autonomous
fi
libbluray_manifest | cmp - "$prefix/share/libbluray-dependencies.sha256"
zlibpc="$zlib/lib/pkgconfig"; zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$xml/share/libxml2-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$bluray_pc_path"
pkg-config --exact-version=1.5.0 libbluray
for pair in "libbluray:$prefix/lib/pkgconfig" "libudfread:$udf/lib/pkgconfig" "fontconfig:$fc/lib/pkgconfig" "freetype2:$ft/lib/pkgconfig" "expat:$expat/lib/pkgconfig" "libxml-2.0:$xml/lib/pkgconfig" "zlib:$zlibpc"; do
    name=${pair%%:*}; root=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$root/$name.pc")"
done
read -r -a cflags <<< "$(pkg-config --static --cflags libbluray)"
read -r -a libs <<< "$(pkg-config --static --libs libbluray)"
for i in "${!libs[@]}"; do if [ "${libs[$i]}" = -lz ]; then libs[$i]="$zliblib"; fi; done
rich_args=(); group_start=(); group_end=()
if [ "$fc_feature" = rich-final ]; then
    rich_args=(-DFREETYPE_FEATURE_PROFILE=rich-final "-DFREETYPE_HARFBUZZ_ROOT=$fc_hb" "-DFREETYPE_ZLIB_ROOT=$zlib" "-DFREETYPE_BZIP2_ROOT=$fc_bzip2" "-DFREETYPE_PNG_ROOT=$fc_png" "-DFREETYPE_BROTLI_ROOT=$fc_brotli")
    group_start=(-Wl,--start-group); group_end=(-Wl,--end-group)
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [ "$fc_feature" = rich-final ]; then
    # Détecter les collisions de symboles globaux forts avant de lier le témoin.
    llvm-nm-${llvm_major} --defined-only --extern-only --format=posix "$prefix/lib/libbluray.a" | awk '$2 ~ /^[TDBCR]$/ {print $1}' | sort -u > "$tmp/bluray-symbols"
    llvm-nm-${llvm_major} --defined-only --extern-only --format=posix "$ft/lib/libfreetype.a" "$fc_hb"/lib/*.a "$fc/lib/libfontconfig.a" "$udf/lib/libudfread.a" "$xml/lib/libxml2.a" "$expat/lib/libexpat.a" "$zliblib" "$fc_bzip2/lib/libbz2.a" "$fc_png/lib/libpng16.a" "$fc_brotli"/lib/*.a | awk '$2 ~ /^[TDBCR]$/ {print $1}' | sort -u > "$tmp/closure-symbols"
    comm -12 "$tmp/bluray-symbols" "$tmp/closure-symbols" > "$tmp/symbol-collisions"
    test ! -s "$tmp/symbol-collisions"
fi
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    mkdir "$tmp/home" "$tmp/cache"
    export HOME="$tmp/home" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/home" XDG_CONFIG_HOME="$tmp/home"
    unset LIBBLURAY_PROPERTIES_ROOT FONTCONFIG_FILE FONTCONFIG_PATH XML_CATALOG_FILES
    "$toolchain/make-test-bluray-fixture.sh" "$ffmpeg" "$muxer" "$generator" "$tmp"
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
check_trace() {
    local trace=$1 selected pair
    for pair in "bluray:$prefix/lib/libbluray.a" "udfread:$udf/lib/libudfread.a" "fontconfig:$fc/lib/libfontconfig.a" "freetype:$ft/lib/libfreetype.a" "expat:$expat/lib/libexpat.a" "xml2:$xml/lib/libxml2.a" "z:$zliblib"; do
        name=${pair%%:*}; path=${pair#*:}
        selected=$(grep -m1 -E "/lib$name.a(\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$path")"
    done
    if [ "$fc_feature" = rich-final ]; then
        local archive
        for archive in "$fc_hb/lib/libharfbuzz.a" "$fc_bzip2/lib/libbz2.a" "$fc_png/lib/libpng16.a" "$fc_brotli/lib/libbrotlidec.a" "$fc_brotli/lib/libbrotlicommon.a"; do
            selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
            test "$(realpath "$selected")" = "$(realpath "$archive")"
        done
        test -z "$(grep -E '/[^ ]*freetype-bootstrap[^ ]*/lib/libfreetype.a' "$trace" || true)"
    fi
}
check_binary() {
    local binary=$1 source
    if [ "$mode" = host ]; then
        for source in directory image stream; do
            timeout 15 "$binary" "$source" "$tmp/disc" "$tmp/disc.iso" "$tmp/disc/BDMV/STREAM/00000.m2ts" metadata
        done
        (cd "$tmp"; sha256sum -c image.sha256)
        test -z "$(find "$tmp/home" "$tmp/cache" -type f -print -quit)"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libbluray.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${group_start[@]}" "${libs[@]}" "${group_end[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libbluray.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(bluray_consumer C)
find_package(libbluray 1.5.0 EXACT CONFIG REQUIRED PATHS "${LIBBLURAY_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE libbluray::bluray)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBBLURAY_PREFIX=$prefix" "-DLIBBLURAY_FREETYPE_ROOT=$ft" "-DLIBBLURAY_EXPAT_ROOT=$expat" "-DLIBBLURAY_FONTCONFIG_ROOT=$fc" "-DLIBBLURAY_LIBUDFREAD_ROOT=$udf" "-DLIBBLURAY_LIBXML2_ROOT=$xml" "-DLIBXML2_ZLIB_LIBRARY=$zliblib" "-DLIBXML2_ZLIB_HEADER_DIR=$zlibinc" "${rich_args[@]}"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "Blu-ray $mode : consommation ordinaire ; aucun test console"
