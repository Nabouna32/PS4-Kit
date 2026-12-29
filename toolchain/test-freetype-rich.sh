#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 9 ] || [ "$#" = 12 ] || { echo "Usage : $0 MODE SDK PREFIX ZLIB BZIP2 PNG BROTLI CREATE_FSELF FEATURE [TTF WOFF2 COLOR_TTF]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") zlib=$(realpath -e "$4") bzip2=$(realpath -e "$5") png=$(realpath -e "$6") brotli=$(realpath -e "$7") fself=$8 feature=$9
toolchain=$(cd "$(dirname "$0")" && pwd)
[ "$feature" = rich-bootstrap ] || { echo "Profil final : utiliser test-freetype-pair.sh avec la fermeture HarfBuzz exacte." >&2; exit 2; }
grep -Fx "$mode" "$prefix/share/freetype-profile"
grep -Fx "$feature" "$prefix/share/freetype-feature-profile"
(cd "$prefix"; sha256sum --quiet -c share/freetype-artifacts.sha256)
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/freetype-zlib.identity"
cmp "$prefix/share/freetype-zlib.identity" "$png/share/libpng-zlib.identity"
for pair in "bzip2:$bzip2" "libpng:$png" "brotli:$brotli"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$prefix/share/freetype-dependencies.sha256"
done
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig:$bzip2/lib/pkgconfig:$png/lib/pkgconfig:$brotli/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=26.7.20 freetype2
test "$(realpath "$(pkg-config --path freetype2)")" = "$prefix/lib/pkgconfig/freetype2.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags freetype2)"
read -r -a libs <<< "$(pkg-config --static --libs freetype2)"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host)
    [ "$#" = 12 ] || exit 2
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    ttf=$(realpath -e "${10}"); woff2=$(realpath -e "${11}"); color=$(realpath -e "${12}")
    gzip -n -c "$ttf" > "$tmp/font.ttf.gz"
    bzip2 -c "$ttf" > "$tmp/font.ttf.bz2"
    ;;
 debug|release)
    [ "$#" = 9 ] || exit 2
    test "$zlib" = "$(realpath -e "$sdk")"
    export PS4_KIT_MODE="$mode"
    cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
    args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
    ;;
 *) exit 2;;
esac
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/libfreetype.a" "$zlib/lib/libz.a" "$bzip2/lib/libbz2.a" "$png/lib/libpng16.a" \
                   "$brotli/lib/libbrotlidec.a" "$brotli/lib/libbrotlicommon.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$archive"
    done
}
check_binary() {
    if [ "$mode" = host ]; then "$1" "$ttf" "$tmp/font.ttf.gz" "$tmp/font.ttf.bz2" "$woff2" "$color"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$1" -out="$1.oelf" --eboot "$1.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$1.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c17; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++17; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-freetype-rich.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
    check_trace "$tmp/$lang.trace"; check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-freetype-rich.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(freetype_rich C)
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_include_directories(probe PRIVATE "${FREETYPE_ZLIB_ROOT}/include")
target_link_libraries(probe PRIVATE Freetype::Freetype)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" \
    "-DFREETYPE_PREFIX=$prefix" "-DFREETYPE_FEATURE_PROFILE=$feature" "-DFREETYPE_ZLIB_ROOT=$zlib" \
    "-DFREETYPE_BZIP2_ROOT=$bzip2" "-DFREETYPE_PNG_ROOT=$png" "-DFREETYPE_BROTLI_ROOT=$brotli"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check_trace "$tmp/cmake.trace"; check_binary "$tmp/build/probe"
echo "FreeType $feature $mode C/C++/CMake : PASS"
