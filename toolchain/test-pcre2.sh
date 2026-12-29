#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/pcre2-profile"
(cd "$prefix"; sha256sum --quiet -c share/pcre2-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in 8 16 32 posix; do
    pkg-config --exact-version=10.50 "libpcre2-$name"
    test "$(realpath "$(pkg-config --path "libpcre2-$name")")" = "$prefix/lib/pkgconfig/libpcre2-$name.pc"
done
test "$("$prefix/bin/pcre2-config" --prefix)" = "$prefix"
test "$("$prefix/bin/pcre2-config" --version)" = 10.50
for name in 8 16 32 -posix; do
    flags=$("$prefix/bin/pcre2-config" "--libs$name")
    [[ "$flags" == "-L$prefix/lib "* ]]
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 name selected
    for name in 8 16 32 posix; do
        selected=$(grep -m1 -E "/libpcre2-$name[.]a(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$prefix/lib/libpcre2-$name.a"
    done
    if [ "$mode" = host ]; then "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags libpcre2-posix libpcre2-16 libpcre2-32)"
read -r -a libs <<< "$(pkg-config --static --libs libpcre2-posix libpcre2-16 libpcre2-32)"
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-pcre2.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-pcre2.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/test-pcre2.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(pcre2_consumer C)
set(PCRE2_USE_STATIC_LIBS ON)
find_package(PCRE2 10.50.0 EXACT CONFIG REQUIRED COMPONENTS 8BIT 16BIT 32BIT POSIX PATHS "${PCRE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-pcre2.c)
target_compile_features(probe PRIVATE c_std_17)
target_link_libraries(probe PRIVATE PCRE2::8BIT PCRE2::16BIT PCRE2::32BIT PCRE2::POSIX)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DPCRE_PREFIX=$prefix"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "PCRE2 $mode C/C++/CMake : PASS"
