#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/bzip2-profile")" = "$mode"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/bzip2-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/bzip2-artifacts.sha256)"
    sha256sum --quiet -c share/bzip2-artifacts.sha256
)
test -s "$prefix/lib/libbz2.a"
test -s "$prefix/include/bzlib.h"
test -s "$prefix/share/licenses/bzip2-LICENSE"
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=1.0.8 bzip2
test "$(realpath "$(pkg-config --path bzip2)")" = "$(realpath "$prefix/lib/pkgconfig/bzip2.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags bzip2)"
read -r -a libs <<< "$(pkg-config --static --libs bzip2)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
else
    export PS4_KIT_MODE="$mode"
fi
for lang in c cpp; do
    if [ "$lang" = c ]; then
        xlang=c; std=c11; driver="$sdk/bin/ps4-kit-cc"
        [ "$mode" != host ] || driver=clang-${llvm_major}
    else
        xlang=c++; std=c++20; driver="$sdk/bin/ps4-kit-c++"
        [ "$mode" != host ] || driver=clang++-${llvm_major}
    fi
    name="$out/probe-$mode-$lang"
    "$driver" -std="$std" -x "$xlang" "${cflags[@]}" -c "$toolchain/test-bzip2.c" -o "$name.o"
    "$driver" "$name.o" -Wl,-t "${libs[@]}" -o "$name" > "$out/$lang-link.log" 2>&1 || { cat "$out/$lang-link.log" >&2; exit 1; }
    selected=$(grep -m1 -E '/libbz2.a(\(|$)' "$out/$lang-link.log" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$prefix/lib/libbz2.a")"
    if [ "$mode" = host ]; then
        timeout 30 "$name"
    else
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in BZ2_bzBuffToBuffCompress BZ2_bzBuffToBuffDecompress BZ2_bzCompress BZ2_bzDecompress BZ2_bzWriteOpen BZ2_bzReadOpen; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    fi
done
# Qualifier l'interface CMake exportée et relocalisable, sans découverte hôte.
mkdir "$out/consumer"
cp "$toolchain/test-bzip2.c" "$out/consumer/probe.c"
cat > "$out/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(bzip2_consumer LANGUAGES C)
find_package(BZip2 1.0.8 EXACT CONFIG REQUIRED PATHS "${BZIP2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_compile_features(probe PRIVATE c_std_11)
target_link_libraries(probe PRIVATE BZip2::BZip2)
EOF
args=()
if [ "$mode" != host ]; then
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
else
    args+=("-DCMAKE_C_COMPILER=clang-${llvm_major}")
fi
cmake -S "$out/consumer" -B "$out/build" -G Ninja "${args[@]}" "-DBZIP2_PREFIX=$prefix"
cmake --build "$out/build"
if [ "$mode" = host ]; then
    timeout 30 "$out/build/probe"
else
    OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$out/build/probe" -out="$out/probe-cmake.oelf" --eboot "$out/probe-cmake.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$out/probe-cmake.oelf" -P "$sdk/cmake/check-oelf.cmake"
    sha256sum "$out/probe-cmake.oelf"
fi
