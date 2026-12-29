#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 6 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE SDK PREFIX FREETYPE EXPAT CREATE_FSELF [HB ZLIB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 ft=$4 expat=$5 fself=$6
shift 6
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/fontconfig-profile"
(cd "$prefix"; sha256sum --quiet -c share/fontconfig-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
source "$toolchain/fontconfig-closure.sh"
fontconfig_closure "$mode" "$ft" "$expat" "$@"
if [ -f "$prefix/share/fontconfig-feature-profile" ]; then
    grep -Fx "$fc_feature" "$prefix/share/fontconfig-feature-profile"
else
    test "$fc_feature" = autonomous
fi
fontconfig_manifest | cmp - "$prefix/share/fontconfig-dependencies.sha256"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$fc_pc_path"
pkg-config --exact-version=2.18.2 fontconfig
pkg-config --exact-version=26.7.20 freetype2
pkg-config --exact-version=2.11.0 expat
for pair in "fontconfig:$prefix" "freetype2:$ft" "expat:$expat"; do
    name=${pair%%:*}; root=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$root/lib/pkgconfig/$name.pc")"
done
read -r -a cflags <<< "$(pkg-config --static --cflags fontconfig)"
read -r -a libs <<< "$(pkg-config --static --libs fontconfig)"
rich_args=(); group_start=(); group_end=()
if [ "$fc_feature" = rich-final ]; then
    for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$fc_zlib/lib/libz.a"; fi; done
    group_start=(-Wl,--start-group); group_end=(-Wl,--end-group)
    rich_args=(-DFREETYPE_FEATURE_PROFILE=rich-final "-DFREETYPE_HARFBUZZ_ROOT=$fc_hb" "-DFREETYPE_ZLIB_ROOT=$fc_zlib" "-DFREETYPE_BZIP2_ROOT=$fc_bzip2" "-DFREETYPE_PNG_ROOT=$fc_png" "-DFREETYPE_BROTLI_ROOT=$fc_brotli")
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    mkdir "$tmp/fonts" "$tmp/cache"
    cp /usr/share/fonts/truetype/dejavu/{DejaVuSans,DejaVuSerif}.ttf "$tmp/fonts/"
    printf '%s  %s\n' b4c632e3cdf9acc7f28758fb5a323c8524d7fc6660d46904d9b6cbe2809c419c "$tmp/fonts/DejaVuSans.ttf" a52c2a69dfc93d0b511b98c1019a57eb3d6a62d328bdf1387f00851b02e3a315 "$tmp/fonts/DejaVuSerif.ttf" > "$tmp/fonts.sha256"
    sha256sum -c "$tmp/fonts.sha256"
    printf '<fontconfig><dir>%s</dir><cachedir>%s</cachedir><config><rescan><int>0</int></rescan></config></fontconfig>\n' "$tmp/fonts" "$tmp/cache" > "$tmp/fonts.conf"
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
check_trace() {
    local trace=$1 selected pair
    for pair in "fontconfig:$prefix" "freetype:$ft" "expat:$expat"; do
        name=${pair%%:*}; root=${pair#*:}
        selected=$(grep -m1 -E "/lib$name.a(\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$root/lib/lib$name.a")"
    done
    if [ "$fc_feature" = rich-final ]; then
        local archive
        for archive in "$fc_hb/lib/libharfbuzz.a" "$fc_zlib/lib/libz.a" "$fc_bzip2/lib/libbz2.a" "$fc_png/lib/libpng16.a" "$fc_brotli/lib/libbrotlidec.a" "$fc_brotli/lib/libbrotlicommon.a"; do
            selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
            test "$(realpath "$selected")" = "$(realpath "$archive")"
        done
        test -z "$(grep -E '/[^ ]*freetype-bootstrap[^ ]*/lib/libfreetype.a' "$trace" || true)"
    fi
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 15 "$binary" "$tmp/fonts.conf" "$tmp/fonts" "$tmp/cache"
        sha256sum -c "$tmp/fonts.sha256"
        test -n "$(find "$tmp/cache" -type f -name '*cache*' -print -quit)"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-fontconfig.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${group_start[@]}" "${libs[@]}" "${group_end[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-fontconfig.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(fontconfig_consumer C)
find_package(Fontconfig 2.18.2 EXACT CONFIG REQUIRED PATHS "${FONTCONFIG_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE Fontconfig::Fontconfig)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DFONTCONFIG_PREFIX=$prefix" "-DFONTCONFIG_FREETYPE_ROOT=$ft" "-DFONTCONFIG_EXPAT_ROOT=$expat" "${rich_args[@]}"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "Fontconfig $mode : consommation ordinaire ; aucun test console"
