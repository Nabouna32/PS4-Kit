#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE INCLUDE LIBZ SDK (host : -)" >&2; exit 2; }
mode=$1
inc=$(realpath -e "$2")
archive=$(realpath -e "$3")
sdk=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
source="$toolchain/test-zlib-sdk.c"
check_trace() {
    local trace=$1
    grep -Fx "$archive" "$trace" >/dev/null || grep -F "$archive(" "$trace" >/dev/null
}
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    cargs=()
    cmake_args=(-DCMAKE_C_COMPILER=clang-${llvm_major} "-DZLIB_ROOT=$(dirname "$inc")")
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
    sdk=$(realpath -e "$sdk")
    test "$inc" = "$sdk/include" && test "$archive" = "$sdk/lib/libz.a"
    env -u PKG_CONFIG_PATH PKG_CONFIG_LIBDIR="$sdk/lib/pkgconfig" pkg-config --exact-version=1.4 zlib
    cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
    cargs=()
    cmake_args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
    fself=$(command -v create-fself)
fi
check_binary() {
    if [ "$mode" = host ]; then
        "$1" "$tmp/synthetic-$2.gz"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$1" -out="$1.oelf" --eboot "$1.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$1.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
"$cc" "${cargs[@]}" -std=c17 -Wall -Wextra -Werror -I"$inc" "$source" "$archive" -Wl,-t -o "$tmp/probe-c" > "$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check_trace "$tmp/c.trace"; check_binary "$tmp/probe-c" c
"$cxx" "${cargs[@]}" -x c++ -std=c++17 -Wall -Wextra -Werror -I"$inc" "$source" -x none "$archive" -Wl,-t -o "$tmp/probe-cxx" > "$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check_trace "$tmp/cxx.trace"; check_binary "$tmp/probe-cxx" cxx
mkdir "$tmp/cmake"
cat > "$tmp/cmake/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(ps4kit-zlib-test C)
set(ZLIB_USE_STATIC_LIBS ON)
find_package(ZLIB 1.4 EXACT REQUIRED)
if(NOT ZLIB_LIBRARY_RELEASE STREQUAL EXPECTED_ARCHIVE OR NOT ZLIB_INCLUDE_DIR STREQUAL EXPECTED_INCLUDE)
  message(FATAL_ERROR "Unexpected zlib provider: ${ZLIB_LIBRARY_RELEASE} / ${ZLIB_INCLUDE_DIR}")
endif()
add_executable(probe "${PROBE_SOURCE}")
set_property(TARGET probe PROPERTY C_STANDARD 17)
target_link_libraries(probe PRIVATE ZLIB::ZLIB)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/cmake" -B "$tmp/build" "${cmake_args[@]}" "-DEXPECTED_ARCHIVE=$archive" "-DEXPECTED_INCLUDE=$inc" "-DPROBE_SOURCE=$source"
cmake --build "$tmp/build" --verbose > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check_trace "$tmp/cmake.trace"; check_binary "$tmp/build/probe" cmake
echo "zlib 1.4: C/C++/CMake $mode PASS"
