#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libplist-profile"
(cd "$prefix"; sha256sum --quiet -c share/libplist-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in libplist-2.0 libplist++-2.0; do
 pkg-config --exact-version=2.9.1 "$name"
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
    local trace=$1 binary=$2 lang=$3 a selected
    local expected=("$prefix/lib/libplist-2.0.a")
    if [ "$lang" = cpp ]; then expected+=("$prefix/lib/libplist++-2.0.a"); fi
    for a in "${expected[@]}"; do
        selected=$(grep -m1 -F "/${a##*/}" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$a")"
    done
    if [ "$mode" = host ]; then "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
for lang in c cpp; do
 driver=$cc; std=c17; name=libplist-2.0; source="$toolchain/test-libplist.c"
 if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; name=libplist++-2.0; source="$toolchain/test-libplist.cpp"; fi
 read -r -a cflags <<< "$(pkg-config --static --cflags "$name")"
 read -r -a libs <<< "$(pkg-config --static --libs "$name")"
 "$driver" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" -c "$source" -o "$tmp/$lang.o"
 "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 check "$tmp/$lang.trace" "$tmp/$lang" "$lang"
done
if [ "$mode" = host ]; then
 read -r -a cflags <<< "$(pkg-config --static --cflags libplist-2.0)"
 read -r -a libs <<< "$(pkg-config --static --libs libplist-2.0)"
 "$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libplist-entropy.c" -Wl,--wrap=getentropy "${libs[@]}" -o "$tmp/entropy"
 "$tmp/entropy"
fi
mkdir "$tmp/consumer"
cp "$toolchain/test-libplist.c" "$toolchain/test-libplist.cpp" "$tmp/consumer/"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(plist_consumer C CXX)
find_package(libplist 2.9.1 EXACT CONFIG REQUIRED PATHS "${LIBPLIST_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-libplist.cpp)
target_compile_features(probe PRIVATE cxx_std_20)
target_link_libraries(probe PRIVATE libplist::plistpp)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DLIBPLIST_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe" cpp
echo "libplist $mode C/C++/CMake : PASS"
