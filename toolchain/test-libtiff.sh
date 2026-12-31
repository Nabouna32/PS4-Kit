#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE SDK PREFIX ZLIB XZ ZSTD JPEG WEBP CREATE_FSELF [LERC LIBDEFLATE]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") zlib=$(realpath -e "$4") xz=$(realpath -e "$5") zstd=$(realpath -e "$6") jpeg=$(realpath -e "$7") webp=$(realpath -e "$8") fself=$9
extra=(); compile_rich=(); link_rich=(); cmake_rich=(); profile=core
if [ "$#" = 11 ]; then
 lerc=$(realpath -e "${10}"); deflate=$(realpath -e "${11}")
 extra=("$lerc" "$deflate"); profile=rich
 compile_rich=(-DTIFF_TEST_RICH)
 link_rich=(-Wl,--wrap=libdeflate_zlib_compress -Wl,--wrap=libdeflate_zlib_decompress)
 cmake_rich=(-DTIFF_FEATURE_PROFILE=rich "-DTIFF_LERC_ROOT=$lerc" "-DTIFF_LIBDEFLATE_ROOT=$deflate")
fi
if [ -e "$prefix/share/libtiff-feature-profile" ]; then grep -Fx "$profile" "$prefix/share/libtiff-feature-profile"; else test "$profile" = core; fi
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libtiff-profile"
(cd "$prefix"; sha256sum --quiet -c share/libtiff-artifacts.sha256)
"$toolchain/check-libtiff-providers.sh" "$mode" "$sdk" "$zlib" "$xz" "$zstd" "$jpeg" "$webp" "${extra[@]}" | cmp - "$prefix/share/libtiff-providers.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig:$xz/lib/pkgconfig:$zstd/lib/pkgconfig:$jpeg/lib/pkgconfig:$webp/lib/pkgconfig"
if [ "$profile" = rich ]; then export PKG_CONFIG_LIBDIR="$PKG_CONFIG_LIBDIR:$lerc/lib/pkgconfig:$deflate/lib/pkgconfig"; fi
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in libtiff-4 libtiffxx-4; do
    pkg-config --exact-version=4.7.2 "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 exe=$2 stream=$3 spec name selected
    local expected=("$prefix/lib/libtiff.a" "$zlib/lib/libz.a" "$xz/lib/liblzma.a" "$zstd/lib/libzstd.a" "$jpeg/lib/libjpeg.a" "$webp/lib/libwebp.a" "$webp/lib/libsharpyuv.a")
    if [ "$profile" = rich ]; then expected+=("$lerc/lib/libLerc.a" "$deflate/lib/libdeflate.a"); fi
    if [ "$stream" = yes ]; then expected+=("$prefix/lib/libtiffxx.a")
    elif grep -Eq '/libtiffxx[.]a(\(|$)' "$trace"; then echo "Archive C++ TIFF non attendue" >&2; return 1; fi
    for spec in "${expected[@]}"; do
        name=$(basename "$spec")
        selected=$(grep -m1 -F "$name" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$spec"
    done
    if [ "$mode" = host ]; then "$exe"
    else
        if [ "$profile" = rich ]; then
            local runtime
            for runtime in libc++.a libc++abi.a; do
                selected=$(grep -m1 -F "/$runtime" "$trace" | sed 's/(.*$//')
                test "$(realpath "$selected")" = "$(realpath "$sdk/lib/$runtime")"
            done
            if grep -F 'libstdc++' "$trace"; then return 1; fi
        fi
        if [ "$fself" = --link-only ]; then
            python3 -B "$toolchain/check-oelf-dynamic.py" "$exe"
        else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
        fi
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags libtiff-4)"
read -r -a libs <<< "$(pkg-config --static --libs libtiff-4)"
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "${compile_rich[@]}" "$toolchain/test-libtiff.c" -Wl,-t "${link_rich[@]}" "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c" no
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" "${compile_rich[@]}" -x c++ "$toolchain/test-libtiff.c" -Wl,-t "${link_rich[@]}" "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx" no
read -r -a cflags <<< "$(pkg-config --static --cflags libtiffxx-4)"
read -r -a libs <<< "$(pkg-config --static --libs libtiffxx-4)"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libtiff-stream.cpp" -Wl,-t "${libs[@]}" -o "$tmp/stream" >"$tmp/stream.trace" 2>&1 || { cat "$tmp/stream.trace"; exit 1; }
check "$tmp/stream.trace" "$tmp/stream" yes
mkdir "$tmp/consumer"
cp "$toolchain/test-libtiff.c" "$toolchain/test-libtiff-stream.cpp" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(tiff_consumer C CXX)
find_package(TIFF 4.7.2 EXACT CONFIG REQUIRED PATHS "${TIFF_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-libtiff.c)
add_executable(stream test-libtiff-stream.cpp)
target_compile_features(probe PRIVATE c_std_17)
target_compile_features(stream PRIVATE cxx_std_17)
target_link_libraries(probe PRIVATE TIFF::TIFF)
target_link_libraries(stream PRIVATE TIFF::CXX)
target_link_options(probe PRIVATE -Wl,-t)
if(TIFF_FEATURE_PROFILE STREQUAL rich)
  target_compile_definitions(probe PRIVATE TIFF_TEST_RICH)
  target_include_directories(probe PRIVATE "${TIFF_LIBDEFLATE_ROOT}/include")
  target_link_options(probe PRIVATE -Wl,--wrap=libdeflate_zlib_compress -Wl,--wrap=libdeflate_zlib_decompress)
endif()
target_link_options(stream PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DTIFF_PREFIX=$prefix" "-DTIFF_ZLIB_ROOT=$zlib" "-DTIFF_XZ_ROOT=$xz" "-DTIFF_ZSTD_ROOT=$zstd" "-DTIFF_JPEG_ROOT=$jpeg" "-DTIFF_WEBP_ROOT=$webp" "${cmake_rich[@]}"
cmake --build "$tmp/build" --target probe >"$tmp/cmake-c.trace" 2>&1 || { cat "$tmp/cmake-c.trace"; exit 1; }
check "$tmp/cmake-c.trace" "$tmp/build/probe" no
cmake --build "$tmp/build" --target stream >"$tmp/cmake-stream.trace" 2>&1 || { cat "$tmp/cmake-stream.trace"; exit 1; }
check "$tmp/cmake-stream.trace" "$tmp/build/stream" yes
echo "TIFF $mode C/C++/CMake et stream : PASS"
