#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 9 ] || [ "$#" = 12 ] || { echo "Usage : $0 MODE SDK PREFIX UDFREAD FREETYPE FONTCONFIG EXPAT LIBXML2 CREATE_FSELF [FFMPEG TSMUXER GENISOIMAGE]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 udf=$4 ft=$5 fc=$6 expat=$7 xml=$8 fself=$9
ffmpeg=${10:-} muxer=${11:-} generator=${12:-}
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libbluray-profile"
(cd "$prefix"; sha256sum --quiet -c share/libbluray-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for pair in "libudfread:$udf" "freetype:$ft" "fontconfig:$fc" "expat:$expat" "libxml2:$xml"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$prefix/share/libbluray-dependencies.sha256"
done
if [ "$mode" = host ]; then
    zlibpc=/usr/lib/x86_64-linux-gnu/pkgconfig; zliblib=/usr/lib/x86_64-linux-gnu/libz.a; zlibinc=/usr/include
else
    zlibpc="$sdk/lib/pkgconfig"; zliblib="$sdk/lib/libz.a"; zlibinc="$sdk/include"
fi
grep -Fx "$(sha256sum "$zliblib" | cut -d' ' -f1)  libz.a" "$xml/share/libxml2-zlib.sha256"
grep -Fx "$(sha256sum "$zlibinc/zlib.h" | cut -d' ' -f1)  zlib.h" "$xml/share/libxml2-zlib.sha256"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$udf/lib/pkgconfig:$ft/lib/pkgconfig:$fc/lib/pkgconfig:$expat/lib/pkgconfig:$xml/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=1.5.0 libbluray
for pair in "libbluray:$prefix/lib/pkgconfig" "libudfread:$udf/lib/pkgconfig" "fontconfig:$fc/lib/pkgconfig" "freetype2:$ft/lib/pkgconfig" "expat:$expat/lib/pkgconfig" "libxml-2.0:$xml/lib/pkgconfig" "zlib:$zlibpc"; do
    name=${pair%%:*}; root=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$root/$name.pc")"
done
read -r -a cflags <<< "$(pkg-config --static --cflags libbluray)"
read -r -a libs <<< "$(pkg-config --static --libs libbluray)"
for i in "${!libs[@]}"; do if [ "${libs[$i]}" = -lz ]; then libs[$i]="$zliblib"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-22; cxx=clang++-22
    args=(-DCMAKE_C_COMPILER=clang-22)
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
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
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
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBBLURAY_PREFIX=$prefix" "-DLIBBLURAY_FREETYPE_ROOT=$ft" "-DLIBBLURAY_EXPAT_ROOT=$expat" "-DLIBBLURAY_FONTCONFIG_ROOT=$fc" "-DLIBBLURAY_LIBUDFREAD_ROOT=$udf" "-DLIBBLURAY_LIBXML2_ROOT=$xml" "-DLIBXML2_ZLIB_LIBRARY=$zliblib" "-DLIBXML2_ZLIB_HEADER_DIR=$zlibinc"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "Blu-ray $mode : consommation ordinaire ; aucun test console"
