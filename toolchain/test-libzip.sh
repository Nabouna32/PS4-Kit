#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || { echo "Usage : $0 MODE SDK PREFIX" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3
test "$(realpath -e "$prefix")" = "$prefix"
(cd "$prefix"; sha256sum --quiet -c share/libzip-artifacts.sha256)
grep -Fx "$mode" "$prefix/share/libzip-profile"
case "$mode" in
 host) unset PS4_KIT_MODE
   cc=clang-$llvm_major; cxx=clang++-$llvm_major
   hostsha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["host_zlib_manifest_sha256"])' "$toolchain/libzip.lock.json")
   zlib="$(dirname "$sdk")/ps4-kit-zlib/$hostsha/host"
   args=(-DCMAKE_C_COMPILER="$cc");;
 debug|release) export PS4_KIT_MODE="$mode"; zlib="$sdk"
   cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
   args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
(cd "$zlib"; sha256sum --quiet -c "$prefix/share/libzip-zlib.sha256")
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig"
pkg-config --exact-version=1.12.1 libzip
pkg-config --exact-version=1.4 zlib
test "$(realpath "$(pkg-config --path libzip)")" = "$prefix/lib/pkgconfig/libzip.pc"
test "$(realpath "$(pkg-config --path zlib)")" = "$zlib/lib/pkgconfig/zlib.pc"
read -r -a flags <<< "$(pkg-config --static --cflags --libs libzip)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
verify() {
 local trace=$1 binary=$2 name
 for name in libzip libz; do
  local root=$prefix line
  if [ "$name" = libz ]; then root=$zlib; fi
  grep -F "/$name.a" "$trace" >/dev/null
  while IFS= read -r line; do
   test "$(realpath "${line%%(*}")" = "$root/lib/$name.a"
  done < <(grep -F "/$name.a" "$trace")
 done
 if [ "$mode" = host ]; then
  timeout 15 "$binary" "$tmp/resource.zip"
  test ! -e "$tmp/resource.zip"
  test -z "$(find "$tmp" -maxdepth 1 -name 'resource.zip.*.part' -print -quit)"
 else
  python3 -B "$toolchain/check-oelf-dynamic.py" "$binary"
 fi
}
for lang in c cpp; do
 driver=$cc; std=c17; xlang=c
 if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
 "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" -c "$toolchain/test-libzip.c" -I"$prefix/include" -o "$tmp/$lang.o"
 "$driver" "$tmp/$lang.o" -Wl,-t "${flags[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 verify "$tmp/$lang.trace" "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libzip.c" "$tmp/consumer/main.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(libzip_consumer C)
if(PREEXISTING)
  find_package(ZLIB 1.4 EXACT REQUIRED)
endif()
if(WRONG_ZLIB)
  add_library(ZLIB::ZLIB STATIC IMPORTED)
  set_target_properties(ZLIB::ZLIB PROPERTIES IMPORTED_LOCATION "/foreign/libz.a")
endif()
find_package(libzip 1.12.1 EXACT CONFIG REQUIRED PATHS "${LIBZIP_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe main.c)
target_link_libraries(probe PRIVATE libzip::zip)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBZIP_PREFIX=$prefix" "-DLIBZIP_ZLIB_ROOT=$zlib"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
verify "$tmp/cmake.trace" "$tmp/build/probe"
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
cmake -S "$tmp/consumer" -B "$tmp/build" -DPREEXISTING=ON "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include"
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
if cmake -S "$tmp/consumer" -B "$tmp/build" -DPREEXISTING=OFF -DWRONG_ZLIB=ON > "$tmp/wrong.log" 2>&1; then
 echo "Fournisseur zlib concurrent accepté" >&2; exit 1
fi
grep -F 'Fournisseur zlib concurrent' "$tmp/wrong.log"

if [ "$mode" = host ]; then
 "$cc" -std=c17 -Wall -Wextra -Werror "$toolchain/test-libzip-entropy.c" -Wl,--wrap=getrandom -Wl,-t "${flags[@]}" -o "$tmp/entropy" > "$tmp/entropy.trace" 2>&1 || { cat "$tmp/entropy.trace"; exit 1; }
 verify "$tmp/entropy.trace" "$tmp/entropy"
fi
echo "libzip $mode C/C++/CMake PASS ; exécution uniquement hôte"
