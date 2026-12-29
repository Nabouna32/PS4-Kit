#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx header-only "$prefix/share/utfcpp-profile"
(cd "$prefix"; sha256sum --quiet -c share/utfcpp-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=4.2.1 utf8cpp
test "$(realpath "$(pkg-config --path utf8cpp)")" = "$prefix/lib/pkgconfig/utf8cpp.pc"
test -z "$(pkg-config --static --libs utf8cpp)"
read -r -a cflags <<< "$(pkg-config --static --cflags utf8cpp)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 path
    path=$(grep -m1 -E '^[.]+ .*/utf8[.]h$' "$trace" | sed -E 's/^[.]+ //')
    test "$(realpath "$path")" = "$prefix/include/utf8cpp/utf8.h"
    if [ "$mode" = host ]; then "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror -H "${cflags[@]}" "$toolchain/test-utfcpp.cpp" -o "$tmp/$std" > "$tmp/$std.trace" 2>&1 || { tail -60 "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-utfcpp.cpp" "$tmp/consumer/probe.cpp"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(utfcpp_consumer CXX)
find_package(utf8cpp 4.2.1 EXACT CONFIG REQUIRED PATHS "${UTFCPP_PREFIX}/share/utf8cpp/cmake" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.cpp)
target_compile_features(probe PRIVATE cxx_std_17)
target_link_libraries(probe PRIVATE utf8cpp::utf8cpp)
target_compile_options(probe PRIVATE -H)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DUTFCPP_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { tail -60 "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "UtfCpp $mode C++17/C++20/CMake : PASS"
