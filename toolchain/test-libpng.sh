#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || [ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libpng-profile"
(cd "$prefix"; sha256sum --quiet -c share/libpng-artifacts.sha256)
case "$mode" in
 host) [ "$#" = 5 ] || exit 2; zlib=$(realpath -e "$5"); unset PS4_KIT_MODE
       cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) [ "$#" = 4 ] || exit 2; zlib=$(realpath -e "$sdk"); export PS4_KIT_MODE="$mode"
       cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
       args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/libpng-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in libpng libpng16; do
    pkg-config --exact-version=1.6.59 "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
read -r -a cflags <<< "$(pkg-config --static --cflags libpng)"
read -r -a libs <<< "$(pkg-config --static --libs libpng)"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/libpng16.a" "$zlib/lib/libz.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$archive"
    done
}
check_binary() {
    if [ "$mode" = host ]; then "$1"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$1" -out="$1.oelf" --eboot "$1.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$1.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c17; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++17; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libpng.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
    check_trace "$tmp/$lang.trace"; check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libpng.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(png_consumer C)
find_package(PNG 1.6.59 EXACT CONFIG REQUIRED PATHS "${PNG_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_include_directories(probe PRIVATE "${PNG_ZLIB_HEADER_DIR}")
target_link_libraries(probe PRIVATE PNG::PNG)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DPNG_PREFIX=$prefix" "-DPNG_ZLIB_LIBRARY=$zlib/lib/libz.a" "-DPNG_ZLIB_HEADER_DIR=$zlib/include"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check_trace "$tmp/cmake.trace"; check_binary "$tmp/build/probe"
echo "libpng $mode C/C++/CMake : PASS"
