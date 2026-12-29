#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 6 ] || { echo "Usage : $0 MODE SDK PREFIX OPENSSL ZLIB CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") ssl=$(realpath -e "$4") zlib=$(realpath -e "$5") fself=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libssh-profile"
cmp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
(cd "$prefix"; sha256sum --quiet -c share/libssh-artifacts.sha256)
(cd "$ssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
test "$(sha256sum "$ssl/share/openssl-artifacts.sha256"|cut -d' ' -f1)" = "$(cat "$prefix/share/libssh-openssl.sha256")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$tmp/z.identity"
cmp "$tmp/z.identity" "$prefix/share/libssh-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ssl/lib/pkgconfig:$zlib/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=0.12.2 libssh
test "$(realpath "$(pkg-config --path libssh)")" = "$prefix/lib/pkgconfig/libssh.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags libssh)"
read -r -a libs <<< "$(pkg-config --static --libs libssh)"
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug) export PS4_KIT_MODE=debug; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug);;
 release) export PS4_KIT_MODE=release; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Release);;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 path selected name
    for path in "$prefix/lib/libssh.a" "$ssl/lib/libcrypto.a" "$zlib/lib/libz.a"; do
        name=$(basename "$path")
        selected=$(grep -m1 -E "/$name(\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$path"
    done
    if [ "$mode" = host ]; then
        mkdir "$binary.fixture"
        "$binary" "$binary.fixture"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c17; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" -I"$prefix/share" "${cflags[@]}" -c "$toolchain/test-libssh.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
    check "$tmp/$lang.trace" "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libssh.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(libssh_consumer C)
find_package(libssh 0.12.2 EXACT CONFIG REQUIRED PATHS "${LIBSSH_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE ssh::ssh)
target_include_directories(probe PRIVATE "${LIBSSH_PREFIX}/share")
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DLIBSSH_PREFIX=$prefix" "-DLIBSSH_OPENSSL_ROOT=$ssl" "-DLIBSSH_ZLIB_ROOT=$zlib"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "libssh $mode C/C++/CMake : PASS"
