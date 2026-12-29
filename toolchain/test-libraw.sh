#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 8 ] || { echo "Usage : $0 MODE SDK PREFIX JPEG LCMS2 ZLIB CREATE_FSELF DNG" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") jpeg=$(realpath -e "$4") lcms=$(realpath -e "$5") zlib=$(realpath -e "$6") fself=$7 dng=$(realpath -e "$8")
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libraw-profile"
grep -Fx thread-safe-static-jpeg-lcms2-zlib "$prefix/share/libraw-capability"
(cd "$prefix"; sha256sum --quiet -c share/libraw-artifacts.sha256)
for spec in "libjpeg-turbo:$jpeg" "lcms2:$lcms"; do
 IFS=: read -r name root <<<"$spec"
 grep -Fx "$mode" "$root/share/$name-profile"
 (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
 grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name" "$prefix/share/libraw-dependencies.sha256"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" >"$tmp/zlib.identity"
cmp "$tmp/zlib.identity" "$prefix/share/libraw-zlib.identity"
cmp "$tmp/zlib.identity" "$jpeg/share/libjpeg-turbo-zlib.identity"
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; test "$zlib" = "$sdk"
   grep -Fx "$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)  sdk" "$prefix/share/libraw-dependencies.sha256"
   cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
   args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE="${mode^}" -DRAW_SDK="$sdk");;
 *) exit 2;;
esac
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$jpeg/lib/pkgconfig:$lcms/lib/pkgconfig:$zlib/lib/pkgconfig"
pkg-config --exact-version=0.22.3 libraw_r
test "$(realpath "$(pkg-config --path libraw_r)")" = "$prefix/lib/pkgconfig/libraw_r.pc"
test "$(pkg-config --static --libs libraw_r)" = "$(pkg-config --static --libs libraw)"
read -r -a cflags <<<"$(pkg-config --static --cflags libraw_r)"
read -r -a libs <<<"$(pkg-config --static --libs libraw_r)"
for i in "${!libs[@]}"; do
 case "${libs[$i]}" in -lz) libs[$i]="$zlib/lib/libz.a";; -ljpeg) libs[$i]="$jpeg/lib/libjpeg.a";; -llcms2) libs[$i]="$lcms/lib/liblcms2.a";; esac
done
check() {
 local trace=$1 exe=$2 name selected
 for name in "$prefix/lib/libraw_r.a" "$jpeg/lib/libjpeg.a" "$lcms/lib/liblcms2.a" "$zlib/lib/libz.a"; do
   selected=$(grep -m1 -F "/${name##*/}" "$trace" | sed 's/(.*$//')
   test "$(realpath "$selected")" = "$name"
 done
 if [ "$mode" = host ]; then
   timeout 30 "$exe" "$dng"
 else
   OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
   cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
   python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libraw.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace" >&2; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-libraw.c" -x none -Wl,-t "${libs[@]}" -o "$tmp/cpp" >"$tmp/cpp.trace" 2>&1 || { cat "$tmp/cpp.trace" >&2; exit 1; }
check "$tmp/cpp.trace" "$tmp/cpp"
mkdir "$tmp/consumer"
cp "$toolchain/test-libraw.c" "$tmp/consumer/main.c"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(raw_consumer C CXX)
find_package(libraw 0.22.3 EXACT CONFIG REQUIRED PATHS "${RAW_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe main.c)
target_link_libraries(probe PRIVATE libraw::libraw)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" -DRAW_PREFIX="$prefix" -DRAW_JPEG_ROOT="$jpeg" -DRAW_LCMS2_ROOT="$lcms" -DRAW_ZLIB_ROOT="$zlib"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
if [ "$mode" = host ]; then
 cat >"$tmp/thread.cpp" <<'CPP'
#include <thread>
#define main raw_probe
#include "test-libraw.c"
#undef main
int main(int argc, char **argv)
{
    int first = -1, second = -1;
    std::thread a([&] { first = raw_probe(argc, argv); });
    std::thread b([&] { second = raw_probe(argc, argv); });
    a.join();
    b.join();
    return first ? first : second;
}
CPP
 "$cxx" -std=c++17 -Wall -Wextra -Werror -I"$toolchain" "${cflags[@]}" "$tmp/thread.cpp" "${libs[@]}" -o "$tmp/two-contexts"
 timeout 30 "$tmp/two-contexts" "$dng"
 "$cc" -std=c17 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer "${cflags[@]}" "$toolchain/test-libraw.c" "${libs[@]}" -o "$tmp/positive-sanitized"
 ASAN_OPTIONS=detect_leaks=1 timeout 30 "$tmp/positive-sanitized" "$dng"
fi
echo "LibRaw $mode : consommation qualifiée ; aucun essai console"
