#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || exit 2
mode=$1 sdk=$2 prefix=$3
test "$(realpath -e "$prefix")" = "$prefix"
(cd "$prefix"; sha256sum --quiet -c share/libsodium-artifacts.sha256)
grep -Fx "$mode" "$prefix/share/libsodium-profile"
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-$major; cxx=clang++-$major; args=(-DCMAKE_C_COMPILER="$cc");;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
 args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=1.0.23 libsodium
test "$(realpath "$(pkg-config --path libsodium)")" = "$prefix/lib/pkgconfig/libsodium.pc"
read -r -a flags <<< "$(pkg-config --static --cflags --libs libsodium)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
verify() {
 local trace=$1 binary=$2
 grep -F "/libsodium.a" "$trace" >/dev/null
 while IFS= read -r line; do test "$(realpath "${line%%(*}")" = "$prefix/lib/libsodium.a"; done < <(grep -F '/libsodium.a' "$trace")
 if [[ $mode == host ]]; then timeout 30 "$binary"
 else
   python3 -B "$toolchain/check-oelf-dynamic.py" "$binary"
   llvm-nm-$major --defined-only "$binary" > "$tmp/defined.txt"
   grep -Eq '[[:space:]]getrandom$' "$tmp/defined.txt"
   grep -Eq '[[:space:]]crypto_aead_xchacha20poly1305_ietf_encrypt$' "$tmp/defined.txt"
 fi
}
for lang in c cpp; do
 driver=$cc; std=c17; xlang=c
 if [[ $lang == cpp ]]; then driver=$cxx; std=c++20; xlang=c++; fi
 "$driver" -std="$std" -Wall -Wextra -Werror -UNDEBUG -x "$xlang" -c "$toolchain/test-libsodium.c" -I"$prefix/include" -o "$tmp/$lang.o"
 "$driver" "$tmp/$lang.o" -Wl,-t "${flags[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 verify "$tmp/$lang.trace" "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libsodium.c" "$tmp/consumer/main.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(sodium_consumer C)
find_package(Sodium 1.0.23 EXACT CONFIG REQUIRED PATHS "${SODIUM_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe main.c)
target_compile_options(probe PRIVATE -UNDEBUG)
target_link_libraries(probe PRIVATE Sodium::sodium)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DSODIUM_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
verify "$tmp/cmake.trace" "$tmp/build/probe"
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
if [[ $mode != host ]]; then
 # The unsupported internal RNG must be absent from target headers and link.
 if printf '#include <sodium.h>\nvoid *f(void){return &randombytes_internal_implementation;}\n' |
    "$cc" -I"$prefix/include" -x c -Werror -fsyntax-only - > "$tmp/internal.log" 2>&1; then
    echo "Générateur interne exposé sur Orbis" >&2; exit 1
 fi
 grep -F 'randombytes_internal_implementation' "$tmp/internal.log"
fi
echo "Libsodium $mode : C/C++/CMake qualifiés."
