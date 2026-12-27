#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 6 ] || [ "$#" = 7 ] || { echo "Usage : $0 MODE SDK PREFIX BROTLI ZLIB CREATE_FSELF [FIXTURE_DIR]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") br=$(realpath -e "$4") zlib=$(realpath -e "$5") fself=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/exiv2-profile"
(cd "$prefix"; sha256sum --quiet -c share/exiv2-artifacts.sha256)
(cd "$br"; sha256sum --quiet -c share/brotli-artifacts.sha256)
sha256sum "$br/share/brotli-artifacts.sha256" | cut -d' ' -f1 | cmp - "$prefix/share/exiv2-brotli-manifest.sha256"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/exiv2-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig:$br/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=0.28.9 exiv2
test "$(realpath "$(pkg-config --path exiv2)")" = "$prefix/lib/pkgconfig/exiv2.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags exiv2)"
read -r -a libs <<< "$(pkg-config --static --libs exiv2)"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host)
   [ "$#" = 7 ] || exit 2
   unset PS4_KIT_MODE
   cxx=clang++-22; args=(-DCMAKE_CXX_COMPILER=clang++-22)
   fixture=$(realpath -e "$7")
   printf '%s  %s\n' b8958627fa830985ea6ff6e68d6d7ef06e06ea37340c50764df6449658068d5f "$fixture/tiny.tiff" b5d1a82782b2bb5cf58b7c5266ec375e20740fbdfbcdd64013d53a71003ce5d4 "$fixture/tiny.png" b4e541c3b41e3d0b9f581be6f04506d54dda0c78762d61afd61dd412a6ceb6ac "$fixture/tiny.jxl" | sha256sum -c -
   ;;
 debug|release)
   [ "$#" = 6 ] || exit 2
   export PS4_KIT_MODE="$mode"
   cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
   ;;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 archive selected
    for archive in "$prefix/lib/libexiv2.a" "$zlib/lib/libz.a" "$br/lib/libbrotlidec.a" "$br/lib/libbrotlicommon.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$archive"
    done
    if grep -E '/lib(iconv|procstat)[.](a|so)' "$trace"; then exit 1; fi
    if [ "$mode" = host ]; then "$binary" "$fixture/tiny.tiff" "$fixture/tiny.png" "$fixture/tiny.jxl"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-exiv2.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" > "$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-exiv2.cpp" "$tmp/consumer/probe.cpp"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(exiv2_consumer CXX)
find_package(exiv2 0.28.9 EXACT CONFIG REQUIRED PATHS "${EXIV2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.cpp)
target_compile_features(probe PRIVATE cxx_std_17)
target_link_libraries(probe PRIVATE Exiv2::exiv2lib)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DEXIV2_PREFIX=$prefix" "-DEXIV2_ZLIB_ROOT=$zlib" "-DEXIV2_BROTLI_ROOT=$br"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "Exiv2 $mode C++17/C++20/CMake : PASS"
