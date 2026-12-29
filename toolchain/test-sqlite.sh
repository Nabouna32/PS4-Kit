#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/sqlite-profile")" = "$mode"
grep -Fx orbis-vfs-identity-v1 "$prefix/share/sqlite-vfs-contract"
cmp "$toolchain/sqlite-3.55.0-orbis-vfs.patch" "$prefix/share/sqlite-3.55.0-orbis-vfs.patch"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/sqlite-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/sqlite-artifacts.sha256)"
    sha256sum --quiet -c share/sqlite-artifacts.sha256
)
test -s "$prefix/lib/libsqlite3.a"
test -s "$prefix/include/sqlite3.h"
test -s "$prefix/share/licenses/SQLite-source-notice.txt"
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=3.55.0 sqlite3
test "$(realpath "$(pkg-config --path sqlite3)")" = "$(realpath "$prefix/lib/pkgconfig/sqlite3.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags sqlite3)"
read -r -a libs <<< "$(pkg-config --static --libs sqlite3)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    # Générer une base synthétique avec une SQLite hôte antérieure, sans la modifier ensuite.
    python3 - "$out/older.sqlite" <<'PY'
import sqlite3
import sys
if sqlite3.sqlite_version_info >= (3, 55, 0):
    raise SystemExit("Une version hôte SQLite antérieure est nécessaire au test de compatibilité")
with sqlite3.connect(sys.argv[1]) as db:
    db.executescript("PRAGMA user_version=7; CREATE TABLE old_items(id INTEGER PRIMARY KEY, value TEXT NOT NULL); INSERT INTO old_items VALUES(1,'older');")
print("Base synthétique créée par SQLite", sqlite3.sqlite_version)
PY
    sha256sum "$out/older.sqlite" > "$out/older.sha256"
    clang-${llvm_major} -std=c11 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-sqlite-vfs.c" "${libs[@]}" -o "$out/vfs"
    mkdir "$out/vfs-data"
    timeout 30 "$out/vfs" "$out/vfs-data"
else
    export PS4_KIT_MODE="$mode"
fi
for lang in c cpp; do
    if [ "$lang" = c ]; then
        xlang=c; std=c11; driver="$sdk/bin/ps4-kit-cc"
        [ "$mode" != host ] || driver=clang-${llvm_major}
    else
        xlang=c++; std=c++20; driver="$sdk/bin/ps4-kit-c++"
        [ "$mode" != host ] || driver=clang++-${llvm_major}
    fi
    name="$out/probe-$mode-$lang"
    "$driver" -std="$std" -x "$xlang" "${cflags[@]}" -c "$toolchain/test-sqlite.c" -o "$name.o"
    "$driver" "$name.o" -Wl,-t "${libs[@]}" -o "$name" > "$out/$lang-link.log" 2>&1 || { cat "$out/$lang-link.log" >&2; exit 1; }
    selected=$(grep -m1 -E '/libsqlite3.a(\(|$)' "$out/$lang-link.log" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$prefix/lib/libsqlite3.a")"
    if [ "$mode" = host ]; then
        timeout 30 "$name" "$out/$lang.sqlite" "$out/missing/$lang.sqlite" "$out/older.sqlite"
    else
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in sqlite3_open_v2 sqlite3_exec sqlite3_prepare_v2 sqlite3session_changeset; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    fi
done
# Qualifier l'interface CMake exportée et relocalisable, sans découverte hôte.
mkdir "$out/consumer"
cp "$toolchain/test-sqlite.c" "$out/consumer/probe.c"
cat > "$out/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(sqlite_consumer LANGUAGES C)
find_package(SQLite3 3.55.0 EXACT CONFIG REQUIRED PATHS "${SQLITE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_compile_features(probe PRIVATE c_std_11)
target_link_libraries(probe PRIVATE SQLite::SQLite3)
EOF
args=()
if [ "$mode" != host ]; then
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
else
    args+=("-DCMAKE_C_COMPILER=clang-${llvm_major}")
fi
cmake -S "$out/consumer" -B "$out/build" -G Ninja "${args[@]}" "-DSQLITE_PREFIX=$prefix"
cmake --build "$out/build"
if [ "$mode" = host ]; then
    timeout 30 "$out/build/probe" "$out/cmake.sqlite" "$out/missing/cmake.sqlite" "$out/older.sqlite"
    sha256sum -c "$out/older.sha256"
else
    OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$out/build/probe" -out="$out/probe-cmake.oelf" --eboot "$out/probe-cmake.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$out/probe-cmake.oelf" -P "$sdk/cmake/check-oelf.cmake"
    sha256sum "$out/probe-cmake.oelf"
fi
