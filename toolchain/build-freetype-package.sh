#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
printf '%s  %s\n' 93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5 "$archive" | sha256sum -c -
mkdir -p "$out/project"
# Réutiliser exactement la cible et préparation versionnées #323/#324.
cat > "$out/project/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(ps4kit_freetype_package C)
include("${PS4KIT_TOOLCHAIN_SOURCE}/PS4KitFreeType.cmake")
set_target_properties(ps4kit_freetype PROPERTIES OUTPUT_NAME freetype)
install(TARGETS ps4kit_freetype ARCHIVE DESTINATION lib)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/PS4Kit/freetype-2.15.0/include/"
        DESTINATION include/freetype2)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/licenses/freetype/"
        DESTINATION share/licenses/freetype)
EOF
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    args+=(-DCMAKE_C_COMPILER=clang-22 -DCMAKE_BUILD_TYPE=Release)
else
    export PS4_KIT_MODE="$mode"
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
fi
prefix="$out/prefix"
cmake -S "$out/project" -B "$out/build" -G Ninja "${args[@]}" \
    "-DPS4KIT_TOOLCHAIN_SOURCE=$toolchain" "-DFREETYPE_ARCHIVE=$archive" "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libfreetype.a"
test -s "$prefix/include/freetype2/ft2build.h"
test -s "$prefix/share/licenses/freetype/docs/FTL.TXT"
llvm-nm-22 --defined-only "$prefix/lib/libfreetype.a" > "$out/defined.txt"
for symbol in FT_Init_FreeType FT_New_Face FT_Load_Char FT_Library_Version FT_Get_Char_Index; do
    grep -E " T $symbol$" "$out/defined.txt"
done
# zlib embarqué de FreeType reste interne, aucune définition globale concurrente.
if grep -E ' [TDB] (inflate.*|deflate.*|crc32.*|adler32.*|zlibVersion|gz(open|read|write|close))$' "$out/defined.txt"; then
    echo "Symboles zlib publics concurrents" >&2; exit 1
fi
printf 'Préfixe de travail FreeType : %s\n' "$prefix"
"$toolchain/package-freetype.sh" "$mode" "$out"
