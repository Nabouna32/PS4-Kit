#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 4 ] || { [ "$#" = 5 ] && [ "$5" = --qualify-consumer-sdk ]; }; } || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF [--qualify-consumer-sdk]" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/aom-profile"
(cd "$prefix"; sha256sum --quiet -c share/aom-artifacts.sha256)
if [ "$#" = 5 ]; then
    # Attestation séparée de la liaison consommateur, sans changer l'identité
    # SDK utilisée lors de la fabrication historique du paquet.
    python3 -B "$toolchain/codec-active-provider.py" "$sdk" libaom "$mode" "$prefix"
elif [ "$mode" != host ]; then
    if [ -f "$prefix/share/sdk-manifest.sha256" ]; then
        sdksha=$(cat "$prefix/share/sdk-manifest.sha256")
    else
        sdksha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["sdk_manifest_sha256"])' "$prefix/share/libaom.lock.json")
    fi
    python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=3.15.3 aom
read -r -a cflags <<<"$(pkg-config --static --cflags aom)"
read -r -a libs <<<"$(pkg-config --static --libs aom)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
 local trace=$1 exe=$2 selected
 selected=$(grep -m1 -F '/libaom.a' "$trace" | sed 's/(.*$//')
 test "$(realpath "$selected")" = "$prefix/lib/libaom.a"
 if [ "$mode" = host ]; then "$exe"
 elif [ "$fself" = "--elf-only" ]; then
  llvm-readelf-"$llvm_major" -h "$exe" | grep -Eq 'X86-64|x86-64'
 else
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libaom.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-libaom.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/"{test-libaom.c,test-dav1d-fixtures.h} "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(aom_consumer C)
find_package(AOM 3.15.3 EXACT CONFIG REQUIRED PATHS "${AOM_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-libaom.c)
target_link_libraries(probe PRIVATE AOM::aom)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DAOM_PREFIX=$prefix"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "AOM $mode C/C++/CMake : PASS"
