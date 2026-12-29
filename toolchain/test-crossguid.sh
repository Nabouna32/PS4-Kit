#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/crossguid-profile"
(cd "$prefix"; sha256sum --quiet -c share/crossguid-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=0.2.3 crossguid
test "$(realpath "$(pkg-config --path crossguid)")" = "$prefix/lib/pkgconfig/crossguid.pc"
test "$(realpath "$(pkg-config --variable=prefix crossguid)")" = "$prefix"
read -r -a cflags <<< "$(pkg-config --static --cflags crossguid)"
read -r -a libs <<< "$(pkg-config --static --libs crossguid)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release)
   sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 | cmp - "$prefix/share/crossguid-sdk-manifest.sha256"
   export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++"
   args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 selected
    selected=$(grep -m1 -E '/libcrossguid.a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$prefix/lib/libcrossguid.a"
    ! grep -Eq '/lib(uuid|crossguid-dgb)\.(a|so)(\(|$)' "$trace"
    if [ "$mode" = host ]; then "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror -UNDEBUG "${cflags[@]}" "$toolchain/test-crossguid.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" > "$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std"
done
if [ "$mode" = host ]; then
    "$cxx" -std=c++17 -Wall -Wextra -Werror -UNDEBUG "${cflags[@]}" "$toolchain/test-crossguid-failure.cpp" -Wl,--wrap=getrandom -Wl,-t "${libs[@]}" -o "$tmp/failure" > "$tmp/failure.trace" 2>&1 || { cat "$tmp/failure.trace"; exit 1; }
    check "$tmp/failure.trace" "$tmp/failure"
fi
mkdir "$tmp/consumer"
cp "$toolchain/test-crossguid.cpp" "$tmp/consumer/probe.cpp"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(crossguid_consumer CXX)
find_package(crossguid 0.2.3 EXACT CONFIG REQUIRED PATHS "${CROSSGUID_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.cpp)
target_compile_options(probe PRIVATE -UNDEBUG)
target_link_libraries(probe PRIVATE crossguid::crossguid)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DCROSSGUID_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "CrossGUID $mode C++17/C++20/CMake : PASS"
