#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libwebp-profile"
(cd "$prefix"; sha256sum --quiet -c share/libwebp-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in webp webpdecoder webpdemux webpmux sharpyuv; do
    pkg-config --exact-version=1.6.0 "lib$name"
    test "$(realpath "$(pkg-config --path "lib$name")")" = "$prefix/lib/pkgconfig/lib$name.pc"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 exe=$2 profile=$3 name selected
    local expected=() forbidden=()
    case "$profile" in
      full) expected=(webpmux webpdemux webp sharpyuv); forbidden=(webpdecoder);;
      decoder) expected=(webpdecoder); forbidden=(webp webpdemux webpmux sharpyuv);;
      sharp) expected=(sharpyuv); forbidden=(webp webpdecoder webpdemux webpmux);;
    esac
    for name in "${expected[@]}"; do
        selected=$(grep -m1 -E "/lib$name[.]a(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$prefix/lib/lib$name.a"
    done
    for name in "${forbidden[@]}"; do
        if grep -Eq "/lib$name[.]a(\\(|$)" "$trace"; then echo "Archive non attendue : $name" >&2; return 1; fi
    done
    if [ "$mode" = host ]; then "$exe"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
    fi
}
for profile in full decoder sharp; do
    micro=()
    case "$profile" in
      full) packages=(libwebpmux libwebpdemux);;
      decoder) packages=(libwebpdecoder); micro=(-DPS4KIT_WEBP_DECODER_ONLY);;
      sharp) packages=(libsharpyuv); micro=(-DPS4KIT_WEBP_SHARPYUV_ONLY);;
    esac
    read -r -a cflags <<< "$(pkg-config --static --cflags "${packages[@]}")"
    read -r -a libs <<< "$(pkg-config --static --libs "${packages[@]}")"
    "$cc" -std=c17 -Wall -Wextra -Werror "${micro[@]}" "${cflags[@]}" "$toolchain/test-libwebp.c" -Wl,-t "${libs[@]}" -o "$tmp/$profile-c" >"$tmp/$profile-c.trace" 2>&1 || { cat "$tmp/$profile-c.trace"; exit 1; }
    check "$tmp/$profile-c.trace" "$tmp/$profile-c" "$profile"
    if [ "$profile" = full ]; then
        "$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-libwebp.c" -Wl,-t "${libs[@]}" -o "$tmp/full-cxx" >"$tmp/full-cxx.trace" 2>&1 || { cat "$tmp/full-cxx.trace"; exit 1; }
        check "$tmp/full-cxx.trace" "$tmp/full-cxx" full
    fi
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libwebp.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(webp_consumer C)
find_package(WebP 1.6.0 EXACT CONFIG REQUIRED PATHS "${WEBP_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
foreach(profile full decoder sharp)
  add_executable(${profile} test-libwebp.c)
  target_compile_features(${profile} PRIVATE c_std_17)
  target_link_options(${profile} PRIVATE -Wl,-t)
endforeach()
target_link_libraries(full PRIVATE WebP::webpmux WebP::webpdemux)
target_compile_definitions(decoder PRIVATE PS4KIT_WEBP_DECODER_ONLY)
target_link_libraries(decoder PRIVATE WebP::webpdecoder)
target_compile_definitions(sharp PRIVATE PS4KIT_WEBP_SHARPYUV_ONLY)
target_link_libraries(sharp PRIVATE WebP::sharpyuv)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DWEBP_PREFIX=$prefix"
for profile in full decoder sharp; do
    cmake --build "$tmp/build" --target "$profile" >"$tmp/$profile-cmake.trace" 2>&1 || { cat "$tmp/$profile-cmake.trace"; exit 1; }
    check "$tmp/$profile-cmake.trace" "$tmp/build/$profile" "$profile"
done
echo "WebP $mode sept sondes C/C++/CMake : PASS"
