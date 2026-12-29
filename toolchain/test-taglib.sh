#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 6 ] || [ "$#" = 8 ] || { echo "Usage : $0 MODE SDK PREFIX UTFCPP ZLIB CREATE_FSELF [FIXTURE_DIR FFMPEG]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") utf=$(realpath -e "$4") zlib=$(realpath -e "$5") fself=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/taglib-profile"
(cd "$prefix"; sha256sum --quiet -c share/taglib-artifacts.sha256)
(cd "$utf"; sha256sum --quiet -c share/utfcpp-artifacts.sha256)
sha256sum "$utf/share/utfcpp-artifacts.sha256" | cut -d' ' -f1 | cmp - "$prefix/share/taglib-utfcpp-manifest.sha256"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/taglib-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig:$utf/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in taglib taglib_c; do
    pkg-config --exact-version=2.3.2 "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
test "$("$prefix/bin/taglib-config" --version)" = 2.3.2
test "$("$prefix/bin/taglib-config" --prefix)" = "$prefix"
cfg_libs=$(TAGLIB_ZLIB_ROOT="$zlib" "$prefix/bin/taglib-config" --libs)
test "$cfg_libs" = "-L$prefix/lib -ltag $zlib/lib/libz.a"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host)
    [ "$#" = 8 ] || exit 2
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major})
    fixture=$(realpath -e "$7"); ff=$(realpath -e "$8")
    ;;
 debug|release)
    [ "$#" = 6 ] || exit 2
    export PS4_KIT_MODE="$mode"
    cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
    args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
    ;;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 api=$3 archive selected
    archives=("$prefix/lib/libtag.a" "$zlib/lib/libz.a")
    if [ "$api" = c ]; then archives+=("$prefix/lib/libtag_c.a"); fi
    for archive in "${archives[@]}"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$archive"
    done
    if [ "$mode" = host ]; then
        local files=() ext before after
        for ext in wav flac mp3; do
            cp "$fixture/silence.$ext" "$tmp/silence.$ext"
            files+=("$tmp/silence.$ext")
        done
        "$binary" "${files[@]}"
        for ext in wav flac mp3; do
            before=$("$ff" -v error -i "$fixture/silence.$ext" -f s16le - | sha256sum | cut -d' ' -f1)
            after=$("$ff" -v error -i "$tmp/silence.$ext" -f s16le - | sha256sum | cut -d' ' -f1)
            test "$before" = "$after"
            printf 'PCM %s préservé SHA %s\n' "$ext" "$after"
        done
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for spec in c++17:taglib c++20:taglib c17:taglib_c; do
    std=${spec%%:*}; pc=${spec#*:}
    read -r -a cflags <<< "$(pkg-config --static --cflags "$pc")"
    read -r -a libs <<< "$(pkg-config --static --libs "$pc")"
    for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
    driver=$cxx; src="$toolchain/test-taglib.cpp"; api=cpp
    if [ "$std" = c17 ]; then driver=$cc; src="$toolchain/test-taglib-c.c"; api=c; fi
    "$driver" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" -c "$src" -o "$tmp/$std.o"
    "$cxx" "$tmp/$std.o" -Wl,-t "${libs[@]}" -o "$tmp/$std" > "$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std" "$api"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-taglib.cpp" "$tmp/consumer/probe.cpp"
cp "$toolchain/test-taglib-c.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(taglib_consumer LANGUAGES C CXX)
find_package(TagLib 2.3.2 EXACT CONFIG REQUIRED PATHS "${TAGLIB_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(cpp probe.cpp)
target_compile_features(cpp PRIVATE cxx_std_17)
target_link_libraries(cpp PRIVATE TagLib::tag)
target_include_directories(cpp PRIVATE "${TAGLIB_ZLIB_ROOT}/include")
target_link_options(cpp PRIVATE -Wl,-t)
add_executable(c probe.c)
set_target_properties(c PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries(c PRIVATE TagLib::tag_c)
target_link_options(c PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DTAGLIB_PREFIX=$prefix" "-DTAGLIB_ZLIB_ROOT=$zlib" "-DTAGLIB_UTFCPP_ROOT=$utf"
for api in cpp c; do
    cmake --build "$tmp/build" --target "$api" > "$tmp/$api-cmake.trace" 2>&1 || { cat "$tmp/$api-cmake.trace"; exit 1; }
    check "$tmp/$api-cmake.trace" "$tmp/build/$api" "$api"
done
echo "TagLib $mode C/C++/CMake : PASS"
