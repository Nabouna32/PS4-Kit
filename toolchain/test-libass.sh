#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 14 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF FT EXPAT HB ZLIB BZIP2 PNG BROTLI FC FRIBIDI UNIBREAK" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4; shift 4
ft=$1 expat=$2 hb=$3 zlib=$4 bz=$5 png=$6 br=$7 fc=$8 fri=$9; shift 9; ub=$1
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/fontconfig-closure.sh"
source "$toolchain/libass-closure.sh"
libass_closure "$mode" "$ft" "$expat" "$hb" "$zlib" "$bz" "$png" "$br" "$fc" "$fri" "$ub"
libass_manifest | cmp - "$prefix/share/libass-dependencies.sha256"
grep -Fx "$mode" "$prefix/share/libass-profile"
(cd "$prefix"; sha256sum --quiet -c share/libass-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ass_pc_path"
pkg-config --exact-version=0.17.5 libass
read -r -a cflags <<< "$(pkg-config --static --cflags libass)"
read -r -a libs <<< "$(pkg-config --static --libs libass)"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [ "$mode" = host ]; then
 unset PS4_KIT_MODE
 cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
 mkdir "$tmp/fonts" "$tmp/cache"
 cp /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf "$tmp/fonts/"
 printf '%s  %s\n' b4c632e3cdf9acc7f28758fb5a323c8524d7fc6660d46904d9b6cbe2809c419c "$tmp/fonts/DejaVuSans.ttf" | sha256sum -c -
 printf '<fontconfig><dir>%s</dir><cachedir>%s</cachedir><config><rescan><int>0</int></rescan></config></fontconfig>\n' "$tmp/fonts" "$tmp/cache" > "$tmp/fonts.conf"
else
 export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
 args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
fi
check() {
    local trace=$1 binary=$2 a selected
    for a in "$prefix/lib/libass.a" "$ft/lib/libfreetype.a" "$hb/lib/libharfbuzz.a" "$fc/lib/libfontconfig.a" "$fri/lib/libfribidi.a" "$ub/lib/libunibreak.a" "$expat/lib/libexpat.a" "$zlib/lib/libz.a" "$bz/lib/libbz2.a" "$png/lib/libpng16.a" "$br/lib/libbrotlidec.a" "$br/lib/libbrotlicommon.a"; do
        selected=$(grep -m1 -E "/${a##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$a")"
    done
    if [ "$mode" = host ]; then timeout 15 "$binary" "$tmp/fonts.conf" "$tmp/fonts/DejaVuSans.ttf"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
for lang in c cpp; do
 driver=$cc; std=c17; xlang=c
 if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
 "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libass.c" -o "$tmp/$lang.o"
 "$driver" "$tmp/$lang.o" -Wl,-t -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 check "$tmp/$lang.trace" "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libass.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(ass_consumer C)
find_package(libass 0.17.5 EXACT CONFIG REQUIRED PATHS "${LIBASS_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE libass::ass)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DLIBASS_PREFIX=$prefix" \
    "-DLIBASS_FREETYPE_ROOT=$ft" "-DLIBASS_EXPAT_ROOT=$expat" "-DLIBASS_HARFBUZZ_ROOT=$hb" \
    "-DLIBASS_FONTCONFIG_ROOT=$fc" "-DLIBASS_FRIBIDI_ROOT=$fri" "-DLIBASS_LIBUNIBREAK_ROOT=$ub" \
    -DFREETYPE_FEATURE_PROFILE=rich-final "-DFREETYPE_HARFBUZZ_ROOT=$hb" "-DFREETYPE_ZLIB_ROOT=$zlib" \
    "-DFREETYPE_BZIP2_ROOT=$bz" "-DFREETYPE_PNG_ROOT=$png" "-DFREETYPE_BROTLI_ROOT=$br"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "libass $mode C/C++/CMake : PASS"
