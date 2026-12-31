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
read -r bz2 xz zstd <<< "$(python3 -B "$toolchain/libzip-codec-providers.py" "$sdk" "$mode" | python3 -B -c 'import json,sys; roots=json.load(sys.stdin)["roots"]; print(roots["bzip2"],roots["liblzma"],roots["zstd"])')"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig:$bz2/lib/pkgconfig:$xz/lib/pkgconfig:$zstd/lib/pkgconfig"
pkg-config --exact-version=1.0.8 bzip2
pkg-config --exact-version=5.8.5 liblzma
pkg-config --exact-version=1.6.0 libzstd
for spec in "bzip2:$bz2" "liblzma:$xz" "libzstd:$zstd"; do
  name=${spec%%:*}; root=${spec#*:}
  test "$(realpath "$(pkg-config --path "$name")")" = "$root/lib/pkgconfig/$name.pc"
done
pkg-config --exact-version=1.12.1 libzip
pkg-config --exact-version=1.4 zlib
test "$(realpath "$(pkg-config --path libzip)")" = "$prefix/lib/pkgconfig/libzip.pc"
test "$(realpath "$(pkg-config --path zlib)")" = "$zlib/lib/pkgconfig/zlib.pc"
read -r -a flags <<< "$(pkg-config --static --cflags --libs libzip)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
verify_link() {
 local trace=$1 name
 for name in libzip libz libbz2 liblzma libzstd; do
  local root line
  case "$name" in
    libzip) root=$prefix;;
    libz) root=$zlib;;
    libbz2) root=$bz2;;
    liblzma) root=$xz;;
    libzstd) root=$zstd;;
  esac
  grep -F "/$name.a" "$trace" >/dev/null
  while IFS= read -r line; do
   test "$(realpath "${line%%(*}")" = "$root/lib/$name.a"
  done < <(grep -F "/$name.a" "$trace")
 done
}
verify() {
 local trace=$1 binary=$2
 verify_link "$trace"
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
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBZIP_PREFIX=$prefix" "-DLIBZIP_ZLIB_ROOT=$zlib" "-DLIBZIP_BZIP2_ROOT=$bz2" "-DLIBZIP_LIBLZMA_ROOT=$xz" "-DLIBZIP_ZSTD_ROOT=$zstd"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
verify "$tmp/cmake.trace" "$tmp/build/probe"
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
cmake -S "$tmp/consumer" -B "$tmp/build" -DPREEXISTING=ON "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include"
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
if cmake -S "$tmp/consumer" -B "$tmp/build" -DPREEXISTING=OFF -DWRONG_ZLIB=ON > "$tmp/wrong.log" 2>&1; then
 echo "Fournisseur zlib concurrent accepté" >&2; exit 1
fi
grep -F 'Fournisseur zlib concurrent' "$tmp/wrong.log"
if cmake -S "$tmp/consumer" -B "$tmp/build" -DWRONG_ZLIB=OFF -DLIBZIP_ZSTD_ROOT="$bz2" > "$tmp/wrong-codec.log" 2>&1; then
 echo "Fournisseur zstd concurrent accepté" >&2; exit 1
fi
grep -F 'zstd' "$tmp/wrong-codec.log"

if [ "$mode" = host ]; then
 "$cc" -std=c17 -Wall -Wextra -Werror "$toolchain/test-libzip-entropy.c" -Wl,--wrap=getrandom -Wl,-t "${flags[@]}" -o "$tmp/entropy" > "$tmp/entropy.trace" 2>&1 || { cat "$tmp/entropy.trace"; exit 1; }
 verify "$tmp/entropy.trace" "$tmp/entropy"
 python3 -B "$toolchain/test-libzip-decoder-fixtures.py" "$tmp/windows"
 "$cc" -std=c17 -Wall -Wextra -Werror "$toolchain/test-libzip-decoder.c" -Wl,-t "${flags[@]}" -o "$tmp/decoder" > "$tmp/decoder.trace" 2>&1 || { cat "$tmp/decoder.trace"; exit 1; }
 verify_link "$tmp/decoder.trace"
 timeout 15 "$tmp/decoder" "$tmp/windows/lzma-small.zip" "$tmp/windows/lzma-large.zip" "$tmp/windows/zstd-small.zip" "$tmp/windows/zstd-large.zip"
fi
echo "libzip $mode C/C++/CMake PASS ; exécution uniquement hôte"
