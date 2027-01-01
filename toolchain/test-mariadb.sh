#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 7 ] || [ "$#" = 8 ]; } || { echo "Usage : $0 MODE SDK PREFIX OPENSSL ZLIB ZSTD CREATE_FSELF|--elf-only [namespaced]" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") ssl=$(realpath -e "$4") zlib=$(realpath -e "$5") zstd=$(realpath -e "$6") fself=$7 layout=${8:-legacy}
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/mariadb-profile"
(cd "$prefix"; sha256sum --quiet -c share/mariadb-artifacts.sha256)
(cd "$ssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
(cd "$zstd"; sha256sum --quiet -c share/zstd-artifacts.sha256)
test "$(sha256sum "$ssl/share/openssl-artifacts.sha256" | cut -d' ' -f1)" = "$(cat "$prefix/share/mariadb-openssl.sha256")"
test "$(sha256sum "$zstd/share/zstd-artifacts.sha256" | cut -d' ' -f1)" = "$(cat "$prefix/share/mariadb-zstd.sha256")"
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/mariadb-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ssl/lib/pkgconfig:$zlib/lib/pkgconfig:$zstd/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=3.4.12 libmariadb
test "$(realpath "$(pkg-config --path libmariadb)")" = "$prefix/lib/pkgconfig/libmariadb.pc"
case "$layout" in
 legacy) flags=();;
 namespaced)
  flags=(-DPS4KIT_MARIADB_NAMESPACED=1)
  test "$(realpath "$(pkg-config --variable=includedir libmariadb)")" = "$prefix/include";;
 *) exit 2;;
esac
read -r -a cflags <<<"$(pkg-config --static --cflags libmariadb)"
read -r -a libs <<<"$(pkg-config --static --libs libmariadb)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major};cxx=clang++-${llvm_major};args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode";cc="$sdk/bin/ps4-kit-cc";cxx="$sdk/bin/ps4-kit-c++";args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
 local trace=$1 exe=$2 name selected archive
 local header
 header=$(grep -m1 -E '^[.]+ .*/mariadb/mysql[.]h$' "$trace" | sed -E 's/^[.]+ //')
 test "$(realpath "$header")" = "$prefix/include/mariadb/mysql.h"
 for name in "$prefix/lib/libmariadb.a" "$ssl/lib/libssl.a" "$ssl/lib/libcrypto.a" "$zlib/lib/libz.a" "$zstd/lib/libzstd.a"; do
  archive=$(basename "$name")
  selected=$(grep -m1 -E "/$archive(\(|$)" "$trace" | sed 's/(.*$//')
  test "$(realpath "$selected")" = "$name"
 done
 if [ "$mode" = host ]; then "$exe"
 elif [ "$fself" = "--elf-only" ]; then
  llvm-readelf-$llvm_major -h "$exe" | grep -E 'Machine:.*X86-64'
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe"
 else
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
"$cc" -std=c17 -Wall -Wextra -Werror -H "${flags[@]}" "${cflags[@]}" "$toolchain/test-mariadb.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror -H "${flags[@]}" "${cflags[@]}" -x c++ "$toolchain/test-mariadb.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/test-mariadb.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(mariadb_consumer C)
if(MDB_CONCURRENT)
  add_library(MariaDB::MariaDB STATIC IMPORTED)
  set_target_properties(MariaDB::MariaDB PROPERTIES IMPORTED_LOCATION "${MARIADB_ZSTD_ROOT}/lib/libzstd.a")
endif()
find_package(MariaDB 3.4.12 EXACT CONFIG REQUIRED PATHS "${MDB_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-mariadb.c)
target_link_libraries(probe PRIVATE MariaDB::MariaDB)
target_link_options(probe PRIVATE -Wl,-t)
target_compile_options(probe PRIVATE -H)
if(MDB_NAMESPACED)
  target_compile_definitions(probe PRIVATE PS4KIT_MARIADB_NAMESPACED=1)
endif()
CMAKE
common=("-DMDB_PREFIX=$prefix" "-DMARIADB_OPENSSL_ROOT=$ssl" "-DMARIADB_ZLIB_ROOT=$zlib" "-DMARIADB_ZSTD_ROOT=$zstd")
namespaced=OFF
[ "$layout" != namespaced ] || namespaced=ON
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "${common[@]}" "-DMDB_NAMESPACED=$namespaced"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
if [ "$layout" = namespaced ]; then
 mkdir -p "$tmp/fake-openssl/share"
 cp "$ssl/share/openssl-artifacts.sha256" "$tmp/fake-openssl/share/"
 printf '\n' >> "$tmp/fake-openssl/share/openssl-artifacts.sha256"
 if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/wrong-manifest" "${args[@]}" "${common[@]}" "-DMARIADB_OPENSSL_ROOT=$tmp/fake-openssl" >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
 grep -F 'Manifeste fournisseur MariaDB different' "$tmp/reject.log"
 if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/concurrent" "${args[@]}" "${common[@]}" -DMDB_CONCURRENT=ON >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
 grep -F 'Fournisseur MariaDB concurrent' "$tmp/reject.log"
 cp -a "$prefix" "$tmp/fake-package"
 printf '\n' >> "$tmp/fake-package/include/mariadb/mysql.h"
 if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/wrong-header" "${args[@]}" "${common[@]}" "-DMDB_PREFIX=$tmp/fake-package" >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
 grep -F 'Archive MariaDB/fermeture differente : include/mariadb/mysql.h' "$tmp/reject.log"
fi
if [ "$mode" = host ] && [ "$layout" = legacy ]; then
 "$cc" -std=c17 -Wall -Wextra -Werror -H "${cflags[@]}" "$toolchain/test-mariadb-refused.c" -Wl,-t "${libs[@]}" -o "$tmp/refused" >"$tmp/refused.trace" 2>&1 || { cat "$tmp/refused.trace"; exit 1; }
 check "$tmp/refused.trace" "$tmp/refused"
fi
echo "MariaDB $mode $layout C/C++/CMake : PASS"
