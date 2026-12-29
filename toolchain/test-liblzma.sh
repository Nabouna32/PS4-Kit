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
test "$(cat "$prefix/share/xz-profile")" = "$mode"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/xz-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/xz-artifacts.sha256)"
    sha256sum --quiet -c share/xz-artifacts.sha256
)
test -s "$prefix/lib/liblzma.a"
test -s "$prefix/include/lzma.h"
test -s "$prefix/share/licenses/liblzma-COPYING.0BSD"
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=5.8.5 liblzma
read -r -a cflags <<< "$(pkg-config --static --cflags liblzma)"
read -r -a libs <<< "$(pkg-config --static --libs liblzma)"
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
    "$driver" -std="$std" -x "$xlang" "${cflags[@]}" -c "$toolchain/test-liblzma.c" -o "$name.o"
    "$driver" "$name.o" "${libs[@]}" -o "$name"
    if [ "$mode" = host ]; then
        "$name"
    else
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in lzma_easy_buffer_encode lzma_stream_buffer_decode lzma_stream_encoder_mt lzma_stream_decoder_mt; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    fi
done
# Qualifier l'interface CMake exportée et relocalisable, sans découverte hôte.
mkdir "$out/consumer"
cp "$toolchain/test-liblzma.c" "$out/consumer/probe.c"
cat > "$out/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(xz_consumer LANGUAGES C)
find_package(liblzma 5.8.5 EXACT CONFIG REQUIRED PATHS "${XZ_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_compile_features(probe PRIVATE c_std_11)
target_link_libraries(probe PRIVATE liblzma::liblzma)
EOF
args=()
if [ "$mode" != host ]; then
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
else
    args+=("-DCMAKE_C_COMPILER=clang-${llvm_major}")
fi
cmake -S "$out/consumer" -B "$out/build" -G Ninja "${args[@]}" "-DXZ_PREFIX=$prefix"
cmake --build "$out/build"
if [ "$mode" = host ]; then
    "$out/build/probe"
else
    OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$out/build/probe" -out="$out/probe-cmake.oelf" --eboot "$out/probe-cmake.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$out/probe-cmake.oelf" -P "$sdk/cmake/check-oelf.cmake"
    sha256sum "$out/probe-cmake.oelf"
fi
