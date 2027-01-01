#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 4 ] || { [ "$#" = 5 ] && [ "$5" = --qualify-consumer-sdk ]; }; } || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF [--qualify-consumer-sdk]" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/mpg123-profile"
(cd "$prefix"; sha256sum --quiet -c share/mpg123-artifacts.sha256)
if [ "$#" = 5 ]; then
    # Qualification consommateur distincte, sans réétiqueter la fabrication.
    python3 -B "$toolchain/codec-active-provider.py" "$sdk" mpg123 "$mode" "$prefix"
elif [ "$mode" != host ]; then
    if [ -f "$prefix/share/sdk-manifest.sha256" ]; then
        sdksha=$(cat "$prefix/share/sdk-manifest.sha256")
    else
        sdksha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["sdk_manifest_sha256"])' "$prefix/share/mpg123.lock.json")
    fi
    python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=1.34.1 libmpg123
read -r -a cflags <<<"$(pkg-config --static --cflags libmpg123)"
read -r -a libs <<<"$(pkg-config --static --libs libmpg123)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
 local trace=$1 exe=$2 selected
 selected=$(grep -m1 -F '/libmpg123.a' "$trace" | sed 's/(.*$//')
 test "$(realpath "$selected")" = "$prefix/lib/libmpg123.a"
 if [ "$mode" = host ]; then "$exe"
 elif [ "$fself" = "--elf-only" ]; then
  llvm-readelf-"$llvm_major" -h "$exe" | grep -Eq 'X86-64|x86-64'
 else
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-mpg123.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-mpg123.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/"{test-mpg123.c,mpg123-silence.h} "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(mpg123_consumer C)
find_package(MPG123 1.34.1 EXACT CONFIG REQUIRED PATHS "${MPG123_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-mpg123.c)
target_link_libraries(probe PRIVATE MPG123::libmpg123)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DMPG123_PREFIX=$prefix"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "MPG123 $mode C/C++/CMake : PASS"
