#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX TINYXML2_PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") modern=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/tinyxml-profile"
grep -Fx "$mode" "$modern/share/tinyxml2-profile"
(cd "$prefix"; sha256sum --quiet -c share/tinyxml-artifacts.sha256)
(cd "$modern"; sha256sum --quiet -c share/tinyxml2-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$modern/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=2.6.2 tinyxml
pkg-config --exact-version=11.0.0 tinyxml2
test "$(realpath "$(pkg-config --path tinyxml)")" = "$prefix/lib/pkgconfig/tinyxml.pc"
test "$(realpath "$(pkg-config --path tinyxml2)")" = "$modern/lib/pkgconfig/tinyxml2.pc"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 paired=$3 selected
    selected=$(grep -m1 -E '/libtinyxml[.]a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$prefix/lib/libtinyxml.a"
    if [ "$paired" = yes ]; then
        selected=$(grep -m1 -E '/libtinyxml2[.]a(\(|$)' "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$modern/lib/libtinyxml2.a"
    elif grep -Eq '/libtinyxml2[.]a(\(|$)' "$trace"; then
        echo "TinyXML2 lié au profil legacy seul" >&2; return 1
    fi
    if [ "$mode" = host ]; then "$binary" "$tmp/$(basename "$binary").xml"
    elif [ "$fself" = --link-only ]; then
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags tinyxml)"
read -r -a libs <<< "$(pkg-config --static --libs tinyxml)"
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-tinyxml.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" >"$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std" no
done
mkdir "$tmp/consumer"
cp "$toolchain/test-tinyxml.cpp" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(tinyxml_consumer CXX)
find_package(tinyxml 2.6.2 EXACT CONFIG REQUIRED PATHS "${TINYXML_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT tinyxml_ARCHIVE_VERSION STREQUAL "2.6.2_2")
  message(FATAL_ERROR "Variante legacy différente")
endif()
find_package(tinyxml2 11.0.0 EXACT CONFIG REQUIRED COMPONENTS static PATHS "${TINYXML2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(legacy test-tinyxml.cpp)
add_executable(pair test-tinyxml.cpp)
foreach(probe legacy pair)
  target_compile_features(${probe} PRIVATE cxx_std_17)
  target_link_libraries(${probe} PRIVATE tinyxml::tinyxml)
  target_link_options(${probe} PRIVATE -Wl,-t)
endforeach()
target_compile_definitions(pair PRIVATE PS4KIT_TEST_TINYXML_PAIR)
target_link_libraries(pair PRIVATE tinyxml2::tinyxml2)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DTINYXML_PREFIX=$prefix" "-DTINYXML2_PREFIX=$modern"
cmake --build "$tmp/build" --target legacy >"$tmp/cmake-legacy.trace" 2>&1 || { cat "$tmp/cmake-legacy.trace"; exit 1; }
check "$tmp/cmake-legacy.trace" "$tmp/build/legacy" no
cmake --build "$tmp/build" --target pair >"$tmp/cmake-pair.trace" 2>&1 || { cat "$tmp/cmake-pair.trace"; exit 1; }
check "$tmp/cmake-pair.trace" "$tmp/build/pair" yes
echo "TinyXML legacy $mode C++17/C++20/CMake + paire TinyXML2 : PASS"
