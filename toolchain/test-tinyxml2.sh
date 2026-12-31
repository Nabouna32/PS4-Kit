#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/tinyxml2-profile"
(cd "$prefix"; sha256sum --quiet -c share/tinyxml2-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=11.0.0 tinyxml2
test "$(realpath "$(pkg-config --path tinyxml2)")" = "$prefix/lib/pkgconfig/tinyxml2.pc"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 selected
    selected=$(grep -m1 -E '/libtinyxml2[.]a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$prefix/lib/libtinyxml2.a"
    if [ "$mode" = host ]; then "$binary" "$tmp/$(basename "$binary").xml"
    elif [ "$fself" = --link-only ]; then
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags tinyxml2)"
read -r -a libs <<< "$(pkg-config --static --libs tinyxml2)"
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-tinyxml2.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" >"$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-tinyxml2.cpp" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(tinyxml2_consumer CXX)
find_package(tinyxml2 11.0.0 EXACT CONFIG REQUIRED COMPONENTS static PATHS "${TINYXML2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT tinyxml2_FOUND)
  message(FATAL_ERROR "TinyXML2 non trouvé après import")
endif()
add_executable(probe test-tinyxml2.cpp)
target_compile_features(probe PRIVATE cxx_std_17)
target_link_libraries(probe PRIVATE tinyxml2::tinyxml2)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DTINYXML2_PREFIX=$prefix"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "TinyXML2 $mode C++17/C++20/CMake : PASS"
