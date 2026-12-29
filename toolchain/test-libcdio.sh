#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || [ "$#" = 6 ]; } || { echo "Usage : $0 MODE SDK PREFIX IMAGE CREATE_FSELF [stat-copy]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") image=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
copy_flags=(); copy_cmake=OFF
if [ "$#" = 6 ]; then
    test "$6" = stat-copy
    test -f "$prefix/share/libcdio-2.4.0-stat-ownership.patch"
    copy_flags=(-DCDIO_TEST_STAT_COPY=1)
    copy_cmake=ON
fi
grep -Fx "$mode" "$prefix/share/libcdio-profile"
(cd "$prefix"; sha256sum --quiet -c share/libcdio-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in libcdio libcdio++ libiso9660 libiso9660++ libudf; do
    pkg-config --exact-version=2.4.0 "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug) export PS4_KIT_MODE=debug; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug);;
 release) export PS4_KIT_MODE=release; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Release);;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 lang=$3 name selected
    required=(libcdio libiso9660)
    if [ "$lang" = c ]; then required+=(libudf); else required+=(libcdio++ libiso9660++); fi
    for name in "${required[@]}"; do
        selected=$(grep -m1 -F "/$name.a" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$prefix/lib/$name.a"
    done
    if [ "$mode" = host ]; then LC_ALL=C.UTF-8 "$binary" "$image"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c17; modules=(libiso9660 libudf)
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; modules=(libiso9660++); fi
    read -r -a cflags <<< "$(pkg-config --static --cflags "${modules[@]}")"
    read -r -a libs <<< "$(pkg-config --static --libs "${modules[@]}")"
    "$driver" -std="$std" -Wall -Wextra -Werror "${copy_flags[@]}" "${cflags[@]}" -c "$toolchain/test-libcdio.$lang" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
    check "$tmp/$lang.trace" "$tmp/$lang" "$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libcdio.c" "$toolchain/test-libcdio.cpp" "$tmp/consumer/"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(cdio_consumer C CXX)
find_package(CDIO 2.4.0 EXACT CONFIG REQUIRED PATHS "${CDIO_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe_c test-libcdio.c)
target_link_libraries(probe_c PRIVATE CDIO::iso9660 CDIO::udf)
target_link_options(probe_c PRIVATE -Wl,-t)
add_executable(probe_cpp test-libcdio.cpp)
target_link_libraries(probe_cpp PRIVATE CDIO::iso9660_cpp)
target_link_options(probe_cpp PRIVATE -Wl,-t)
if(CDIO_TEST_STAT_COPY)
  target_compile_definitions(probe_c PRIVATE CDIO_TEST_STAT_COPY=1)
  target_compile_definitions(probe_cpp PRIVATE CDIO_TEST_STAT_COPY=1)
endif()
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DCDIO_PREFIX=$prefix" "-DCDIO_TEST_STAT_COPY=$copy_cmake"
for lang in c cpp; do
    cmake --build "$tmp/build" --target "probe_$lang" >"$tmp/cmake-$lang.trace" 2>&1 || { cat "$tmp/cmake-$lang.trace"; exit 1; }
    check "$tmp/cmake-$lang.trace" "$tmp/build/probe_$lang" "$lang"
done
echo "libcdio $mode C/C++/CMake : PASS"
