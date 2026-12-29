#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 9 ] || [ "$#" = 10 ] || { echo "Usage : $0 MODE SDK PREFIX FT_BOOTSTRAP ZLIB BZIP2 PNG BROTLI CREATE_FSELF [TTF]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") ft=$(realpath -e "$4") zlib=$(realpath -e "$5") bzip2=$(realpath -e "$6") png=$(realpath -e "$7") brotli=$(realpath -e "$8") fself=$9
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/harfbuzz-profile"
grep -Fx ft-bootstrap-build "$prefix/share/harfbuzz-feature-profile"
(cd "$prefix"; sha256sum --quiet -c share/harfbuzz-artifacts.sha256)
(cd "$ft"; sha256sum --quiet -c share/freetype-artifacts.sha256)
sha256sum "$ft/share/freetype-artifacts.sha256" | cut -d' ' -f1 | cmp - "$prefix/share/harfbuzz-ft-bootstrap.sha256"
python3 -B "$toolchain/freetype-header-identity.py" "$ft/include/freetype2" | cmp - "$prefix/share/harfbuzz-ft-headers.sha256"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/harfbuzz-zlib.identity"
cmp "$prefix/share/harfbuzz-zlib.identity" "$png/share/libpng-zlib.identity"
for pair in "bzip2:$bzip2" "libpng:$png" "brotli:$brotli"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$prefix/share/harfbuzz-dependencies.sha256"
done
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ft/lib/pkgconfig:$zlib/lib/pkgconfig:$bzip2/lib/pkgconfig:$png/lib/pkgconfig:$brotli/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
modules=(harfbuzz-vector harfbuzz-raster harfbuzz-subset)
for module in harfbuzz "${modules[@]}"; do
    pkg-config --exact-version=15.2.0 "$module"
    test "$(realpath "$(pkg-config --path "$module")")" = "$prefix/lib/pkgconfig/$module.pc"
done
read -r -a cflags <<< "$(pkg-config --static --cflags "${modules[@]}")"
read -r -a libs <<< "$(pkg-config --static --libs "${modules[@]}")"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host)
    [ "$#" = 10 ] || exit 2
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    font=$(realpath -e "${10}")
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
    for archive in "$prefix/lib/libharfbuzz.a" "$prefix/lib/libharfbuzz-vector.a" "$prefix/lib/libharfbuzz-raster.a" "$prefix/lib/libharfbuzz-subset.a" \
                   "$ft/lib/libfreetype.a" "$zlib/lib/libz.a" "$bzip2/lib/libbz2.a" "$png/lib/libpng16.a" \
                   "$brotli/lib/libbrotlidec.a" "$brotli/lib/libbrotlicommon.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$archive"
    done
}
check_binary() {
    if [ "$mode" = host ]; then "$1" "$font"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$1" -out="$1.oelf" --eboot "$1.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$1.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c17; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++17; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-harfbuzz.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
    check_trace "$tmp/$lang.trace"; check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-harfbuzz.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(harfbuzz_bootstrap C)
find_package(harfbuzz 15.2.0 EXACT CONFIG REQUIRED COMPONENTS vector raster subset PATHS "${HARFBUZZ_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_include_directories(probe PRIVATE "${FREETYPE_ZLIB_ROOT}/include")
target_link_libraries(probe PRIVATE harfbuzz::vector harfbuzz::raster harfbuzz::subset)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" \
    "-DHARFBUZZ_PREFIX=$prefix" "-DHARFBUZZ_ALLOW_BOOTSTRAP=TRUE" "-DHARFBUZZ_FREETYPE_ROOT=$ft" "-DFREETYPE_FEATURE_PROFILE=rich-bootstrap" "-DFREETYPE_ZLIB_ROOT=$zlib" \
    "-DFREETYPE_BZIP2_ROOT=$bzip2" "-DFREETYPE_PNG_ROOT=$png" "-DFREETYPE_BROTLI_ROOT=$brotli"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check_trace "$tmp/cmake.trace"; check_binary "$tmp/build/probe"
echo "HarfBuzz bootstrap $mode C/C++/CMake : PASS"
