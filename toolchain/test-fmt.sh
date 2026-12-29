#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/fmt-profile"
(cd "$prefix"; sha256sum --quiet -c share/fmt-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in fmt fmt-c; do
    pkg-config --exact-version=12.2.1 "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 profile=$3 archive selected
    if [ "$profile" = header ]; then
        if grep -E '/libfmt(-c)?[.]a(\(|$)' "$trace"; then exit 1; fi
    else
        local archives=(libfmt.a)
        if [ "$profile" = c ]; then archives+=(libfmt-c.a); fi
        for archive in "${archives[@]}"; do
            selected=$(grep -m1 -E "/$archive(\\(|$)" "$trace" | sed 's/(.*$//')
            test "$(realpath "$selected")" = "$prefix/lib/$archive"
        done
    fi
    if [ "$mode" = host ]; then
        if [ "$profile" = cpp ]; then "$binary" "$tmp/$(basename "$binary").txt"; else "$binary"; fi
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags fmt)"
read -r -a libs <<< "$(pkg-config --static --libs fmt)"
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-fmt.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" >"$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std" cpp
done
read -r -a cflags <<< "$(pkg-config --static --cflags fmt-c)"
read -r -a libs <<< "$(pkg-config --static --libs fmt-c)"
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" -c "$toolchain/test-fmt.c" -o "$tmp/c.o"
"$cxx" "$tmp/c.o" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c" c
mkdir "$tmp/consumer"
cp "$toolchain/test-fmt.cpp" "$toolchain/test-fmt.c" "$toolchain/test-fmt-header-only.cpp" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(fmt_consumer C CXX)
find_package(fmt 12.2.1 EXACT CONFIG REQUIRED PATHS "${FMT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe_cpp test-fmt.cpp)
target_compile_features(probe_cpp PRIVATE cxx_std_17)
target_link_libraries(probe_cpp PRIVATE fmt::fmt)
target_link_options(probe_cpp PRIVATE -Wl,-t)
add_executable(probe_c test-fmt.c)
target_link_libraries(probe_c PRIVATE fmt::fmt-c)
target_link_options(probe_c PRIVATE -Wl,-t)
add_executable(probe_header test-fmt-header-only.cpp)
target_compile_features(probe_header PRIVATE cxx_std_17)
target_link_libraries(probe_header PRIVATE fmt::fmt-header-only)
target_link_options(probe_header PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DFMT_PREFIX=$prefix"
for profile in cpp c header; do
    cmake --build "$tmp/build" --target "probe_$profile" >"$tmp/$profile-cmake.trace" 2>&1 || { cat "$tmp/$profile-cmake.trace"; exit 1; }
    check "$tmp/$profile-cmake.trace" "$tmp/build/probe_$profile" "$profile"
done
echo "fmt $mode C/C++17/C++20/CMake/header-only : PASS"
