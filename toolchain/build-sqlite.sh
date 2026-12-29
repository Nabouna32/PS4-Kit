#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK ARCHIVE OUTPUT" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
printf '%s  %s\n' c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782 "$archive" | sha256sum -c -
test "$(openssl dgst -sha3-256 -r "$archive" | cut -d' ' -f1)" = d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out"
unzip -q "$archive" -d "$out"
source="$out/sqlite-amalgamation-3550000"
prefix="$out/prefix"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/sqlite-3.55.0-orbis-vfs.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
else
    export PS4_KIT_MODE="$mode"
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
cmake -S "$toolchain/sqlite" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DSQLITE_SOURCE="$source" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include
cmake --build "$out/build" --target sqlite3 --parallel "${JOBS:-3}"
cmake --install "$out/build"
test -s "$prefix/lib/libsqlite3.a"
test -s "$prefix/include/sqlite3.h"
test -s "$prefix/include/sqlite3ext.h"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libsqlite3.a" > "$out/sqlite-defined.txt"
if grep -E '[[:space:]]sqlite3_(load_extension|enable_load_extension)$' "$out/sqlite-defined.txt"; then
    echo "Chargement dynamique SQLite non qualifié : refus" >&2
    exit 1
fi
mkdir -p "$prefix/share/licenses"
grep -Fq 'The author disclaims copyright to this source code' "$source/sqlite3.h"
sed -n '1,10p' "$source/sqlite3.h" > "$prefix/share/licenses/SQLite-source-notice.txt"
printf '%s\n' '*/' 'https://sqlite.org/copyright.html' >> "$prefix/share/licenses/SQLite-source-notice.txt"
printf '%s\n' "$mode" > "$prefix/share/sqlite-profile"
cp "$toolchain/sqlite-3.55.0-orbis-vfs.patch" "$prefix/share/"
printf '%s\n' 'orbis-vfs-identity-v1' > "$prefix/share/sqlite-vfs-contract"
cat > "$prefix/share/sqlite-source.sha256" <<'EOF'
# https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip
# SHA3-256 officiel : d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214
c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782  sqlite-amalgamation-3550000.zip
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/sqlite-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/sqlite-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=3.55.0 sqlite3
pkg-config --static --cflags --libs sqlite3
printf 'Préfixe autonome SQLite : %s\n' "$prefix"
