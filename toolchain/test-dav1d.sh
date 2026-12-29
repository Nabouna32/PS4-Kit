#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/dav1d-profile"
(cd "$prefix"; sha256sum --quiet -c share/dav1d-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.5.5 dav1d
test "$(realpath "$(pkg-config --path dav1d)")" = "$(realpath "$prefix/lib/pkgconfig/dav1d.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags dav1d)"
read -r -a libs <<< "$(pkg-config --static --libs dav1d)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
check_trace() {
    local trace=$1 archive selected
    for archive in libdav1d.a; do
        selected=$(grep -m1 -E "/${archive}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$prefix/lib/$archive")"
    done
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        local output="$tmp/pixels-$(basename "$binary")" start end
        start=$(date +%s%N)
        timeout 10 "$binary" "$output"
        end=$(date +%s%N)
        printf 'Durée du témoin hôte (6 décodages minuscules, pas un benchmark) : %d ms\n' "$(((end-start)/1000000))"
        local run
        for run in 0 1 2; do
            printf '%s  %s\n' \
                86b9d9a3c2e079dc8aba5e7f163dcf2ade0a1293769ceb4778bf5e4c063cb1a9 "$output-8-$run.yuv" \
                5ded9121b7885caa2e13e9d44b1cfdbc566eba5cb6410573cb43b254701ca7bf "$output-10-$run.yuv" | sha256sum -c -
        done
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-dav1d.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-dav1d.c" "$tmp/consumer/probe.c"
cp "$toolchain/test-dav1d-fixtures.h" "$tmp/consumer/"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(dav1d_consumer C)
find_package(dav1d 1.5.5 EXACT CONFIG REQUIRED PATHS "${DAV1D_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE dav1d::dav1d)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DDAV1D_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "dav1d $mode : consommation ordinaire ; aucun test console"
