#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 7 ] || { echo "Usage : $0 MODE SDK PREFIX OPENSSL ZLIB ZSTD CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") ssl=$(realpath -e "$4") zlib=$(realpath -e "$5") zstd=$(realpath -e "$6") fself=$7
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
read -r -a cflags <<<"$(pkg-config --static --cflags libmariadb)"
read -r -a libs <<<"$(pkg-config --static --libs libmariadb)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-22;cxx=clang++-22;args=(-DCMAKE_C_COMPILER=clang-22);;
 debug|release) export PS4_KIT_MODE="$mode";cc="$sdk/bin/ps4-kit-cc";cxx="$sdk/bin/ps4-kit-c++";args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
 local trace=$1 exe=$2 name selected archive
 for name in "$prefix/lib/libmariadb.a" "$ssl/lib/libssl.a" "$ssl/lib/libcrypto.a" "$zlib/lib/libz.a" "$zstd/lib/libzstd.a"; do
  archive=$(basename "$name")
  selected=$(grep -m1 -E "/$archive(\(|$)" "$trace" | sed 's/(.*$//')
  test "$(realpath "$selected")" = "$name"
 done
 if [ "$mode" = host ]; then "$exe"
 else
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-mariadb.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-mariadb.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/test-mariadb.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(mariadb_consumer C)
find_package(MariaDB 3.4.12 EXACT CONFIG REQUIRED PATHS "${MDB_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-mariadb.c)
target_link_libraries(probe PRIVATE MariaDB::MariaDB)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DMDB_PREFIX=$prefix" "-DMARIADB_OPENSSL_ROOT=$ssl" "-DMARIADB_ZLIB_ROOT=$zlib" "-DMARIADB_ZSTD_ROOT=$zstd"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
if [ "$mode" = host ]; then
 "$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-mariadb-refused.c" -Wl,-t "${libs[@]}" -o "$tmp/refused" >"$tmp/refused.trace" 2>&1 || { cat "$tmp/refused.trace"; exit 1; }
 check "$tmp/refused.trace" "$tmp/refused"
fi
echo "MariaDB $mode C/C++/CMake : PASS"
