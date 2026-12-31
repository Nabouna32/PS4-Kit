#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX HOST_PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") host=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/flatbuffers-variant.sh"
cmp "$fb_lock" "$prefix/share/flatbuffers.lock.json"
cmp "$fb_lock" "$host/share/flatbuffers.lock.json"
grep -Fx "$mode" "$prefix/share/flatbuffers-profile"
grep -Fx host "$host/share/flatbuffers-profile"
(cd "$prefix"; sha256sum --quiet -c share/flatbuffers-artifacts.sha256)
(cd "$host"; sha256sum --quiet -c share/flatbuffers-artifacts.sha256)
diff -qr "$host/include" "$prefix/include"
manifest=$(sha256sum "$host/share/flatbuffers-artifacts.sha256" | cut -d' ' -f1)
test "$("$host/bin/flatc" --version)" = "flatc version $version"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in flatbuffers flatbuffers-headers; do
    pkg-config --exact-version="$version" "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
test -z "$(pkg-config --static --libs flatbuffers-headers)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/generated" "$tmp/replay"
schema="$toolchain/test-flatbuffers.fbs"
json="$toolchain/test-flatbuffers.json"
for dir in generated replay; do
    "$host/bin/flatc" --cpp --scoped-enums --cpp-std c++17 --gen-object-api -o "$tmp/$dir" "$schema"
    "$host/bin/flatc" --binary --strict-json -o "$tmp/$dir" "$schema" "$json"
done
diff -qr "$tmp/generated" "$tmp/replay"
binary="$tmp/generated/test-flatbuffers.bin"
sha256sum "$binary"
case "$mode" in
 host)
   test "$prefix" = "$host"; unset PS4_KIT_MODE
   cxx=clang++-${llvm_major}; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major}); macro=(-DPS4KIT_TEST_FB_PARSER);;
 debug|release)
   export PS4_KIT_MODE="$mode"; test -z "$(pkg-config --static --libs flatbuffers)"
   cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}"); macro=();;
 *) exit 2;;
esac
check() {
    local trace=$1 exe=$2 parser=$3 selected
    if [ "$parser" = yes ]; then
        selected=$(grep -m1 -E '/libflatbuffers[.]a(\(|$)' "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$prefix/lib/libflatbuffers.a"
    else
        if grep -Eq '/libflatbuffers[.]a(\(|$)' "$trace"; then
            echo 'Archive parser hôte liée dans le runtime en-têtes' >&2
            return 1
        fi
    fi
    if [ "$mode" = host ]; then "$exe" "$schema" "$json" "$binary"
    elif [ "$fself" = --link-only ]; then
        python3 -B "$toolchain/check-oelf-dynamic.py" "$exe"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags flatbuffers)"
read -r -a libs <<< "$(pkg-config --static --libs flatbuffers)"
parser=no
[ "$mode" != host ] || parser=yes
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror -I"$tmp/generated" "${macro[@]}" "${cflags[@]}" "$toolchain/test-flatbuffers.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" >"$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std" "$parser"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-flatbuffers.cpp" "$schema" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(flatbuffers_consumer CXX)
find_package(flatbuffers ${FB_VERSION} EXACT CONFIG REQUIRED PATHS "${FB_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT TARGET flatbuffers::flatc)
  message(FATAL_ERROR "flatc hôte exact requis")
endif()
get_target_property(_flatc flatbuffers::flatc IMPORTED_LOCATION)
if(NOT _flatc STREQUAL "${FLATBUFFERS_HOST_ROOT}/bin/flatc")
  message(FATAL_ERROR "flatc hôte non conforme")
endif()
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/test-flatbuffers_generated.h"
  COMMAND flatbuffers::flatc --cpp --scoped-enums --cpp-std c++17 --gen-object-api -o "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/test-flatbuffers.fbs"
  DEPENDS flatbuffers::flatc "${CMAKE_CURRENT_SOURCE_DIR}/test-flatbuffers.fbs" VERBATIM)
add_executable(probe test-flatbuffers.cpp "${CMAKE_CURRENT_BINARY_DIR}/test-flatbuffers_generated.h")
target_include_directories(probe PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(probe PRIVATE flatbuffers::flatbuffers)
if(NOT CMAKE_CROSSCOMPILING)
  target_compile_definitions(probe PRIVATE PS4KIT_TEST_FB_PARSER)
endif()
target_compile_features(probe PRIVATE cxx_std_17)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DFB_PREFIX=$prefix" "-DFB_VERSION=$version" "-DFLATBUFFERS_HOST_ROOT=$host" "-DFLATBUFFERS_HOST_MANIFEST_SHA256=$manifest"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
cmp "$tmp/generated/test-flatbuffers_generated.h" "$tmp/build/test-flatbuffers_generated.h"
check "$tmp/cmake.trace" "$tmp/build/probe" "$parser"
echo "FlatBuffers $mode C++17/C++20/CMake + flatc exact : PASS"
