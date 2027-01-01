#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/lerc-profile"
(cd "$prefix"; sha256sum --quiet -c share/lerc-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=4.3.1 Lerc
test "$(realpath "$(pkg-config --path Lerc)")" = "$prefix/lib/pkgconfig/Lerc.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags Lerc)"
read -r -a libs <<< "$(pkg-config --static --libs Lerc)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 selected
    selected=$(grep -m1 -E '/libLerc.a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$prefix/lib/libLerc.a"
    if [ "$mode" = host ]; then "$binary"
    else
        local runtime
        for runtime in libc++.a libc++abi.a; do
            selected=$(grep -m1 -F "/$runtime" "$trace" | sed 's/(.*$//')
            test "$(realpath "$selected")" = "$(realpath "$sdk/lib/$runtime")"
        done
        if grep -F 'libstdc++' "$trace"; then echo "Runtime C++ hôte en cible" >&2; return 1; fi
        if [ "$fself" = "--elf-only" ]; then
            llvm-readelf-"$llvm_major" -h "$binary" | grep -Eq 'X86-64|x86-64'
        else
            OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
            cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
            python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
        fi
    fi
}
for lang in c cpp; do
    driver=$cc; std=c17; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-lerc.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
    check "$tmp/$lang.trace" "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-lerc.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(lerc_consumer C)
find_package(Lerc 4.3.1 EXACT CONFIG REQUIRED PATHS "${LERC_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE Lerc::Lerc)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DLERC_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "lerc $mode C/C++/CMake : PASS"
