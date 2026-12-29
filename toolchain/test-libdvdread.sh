#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || [ "$#" = 7 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF [FFMPEG DVDAUTHOR GENISOIMAGE]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 fself=$4 ffmpeg=${5:-} author=${6:-} generator=${7:-}
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/dvdread-profile"
(cd "$prefix"; sha256sum --quiet -c share/dvdread-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=7.1.1 dvdread
test "$(realpath "$(pkg-config --path dvdread)")" = "$(realpath "$prefix/lib/pkgconfig/dvdread.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags dvdread)"
read -r -a libs <<< "$(pkg-config --static --libs dvdread)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    "$toolchain/make-test-dvd-fixture.sh" "$ffmpeg" "$author" "$generator" "$tmp"
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
check_trace() {
    local trace=$1 selected
    selected=$(grep -m1 -E '/libdvdread.a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$prefix/lib/libdvdread.a")"
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        local source baseline="" actual
        for source in directory image stream; do
            timeout 15 "$binary" "$source" "$tmp/dvd" "$tmp/original.iso" \
                "$tmp/dvd/VIDEO_TS/VTS_01_1.VOB" > "$tmp/$source-result.txt" 2>&1 || { cat "$tmp/$source-result.txt"; return 1; }
            cat "$tmp/$source-result.txt"
            actual=$(sed -n 's/^DiscID : //p' "$tmp/$source-result.txt")
            test -n "$actual"
            if [ -z "$baseline" ]; then baseline=$actual; else test "$actual" = "$baseline"; fi
        done
        sha256sum -c "$tmp/image.sha256"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libdvdread.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libdvdread.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(udfread_consumer C)
find_package(dvdread 7.1.1 EXACT CONFIG REQUIRED PATHS "${DVDREAD_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE dvdread::dvdread)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DDVDREAD_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "dvdread $mode : consommation ordinaire ; aucun test console"
