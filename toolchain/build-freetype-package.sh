#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 4 ] || [ "$#" = 9 ] || [ "$#" = 10 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT [rich-bootstrap ZLIB BZIP2 PNG BROTLI | rich-final ZLIB BZIP2 PNG BROTLI HB]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
feature=autonomous
if [ "$#" -ge 9 ]; then
    feature=$5
    { [ "$feature" = rich-bootstrap ] && [ "$#" = 9 ]; } || { [ "$feature" = rich-final ] && [ "$#" = 10 ]; } || exit 2
    if [ "$feature" = rich-final ]; then hb=$(realpath -e "${10}"); fi
    zlib=$(realpath -e "$6"); bzip2=$(realpath -e "$7")
    png=$(realpath -e "$8"); brotli=$(realpath -e "$9")
    if [ "$mode" != host ]; then test "$zlib" = "$(realpath -e "$sdk")"; fi
fi
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
printf '%s  %s\n' 93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5 "$archive" | sha256sum -c -
mkdir -p "$out/project"
if [[ "$feature" = rich-* ]]; then
    bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
    cmp "$out/zlib-identity" "$png/share/libpng-zlib.identity"
    for pair in "bzip2:$bzip2" "libpng:$png" "brotli:$brotli"; do
        name=${pair%%:*}; root=${pair#*:}
        grep -Fx "$mode" "$root/share/$name-profile"
        (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
        printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
    done > "$out/freetype-dependencies"
    if [ "$feature" = rich-final ]; then
        grep -Fx "$mode" "$hb/share/harfbuzz-profile"
        grep -Fx ft-bootstrap-build "$hb/share/harfbuzz-feature-profile"
        (cd "$hb"; sha256sum --quiet -c share/harfbuzz-artifacts.sha256)
        cmp "$out/zlib-identity" "$hb/share/harfbuzz-zlib.identity"
        cmp "$out/freetype-dependencies" "$hb/share/harfbuzz-dependencies.sha256"
        printf '%s  harfbuzz-artifacts.sha256\n' "$(sha256sum "$hb/share/harfbuzz-artifacts.sha256" | cut -d' ' -f1)" >> "$out/freetype-dependencies"
    fi
fi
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
    args+=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release)
else
    export PS4_KIT_MODE="$mode"
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
fi
if [[ "$feature" = rich-* ]]; then
    args+=("-DFREETYPE_FEATURE_PROFILE=$feature" "-DFREETYPE_ZLIB_ROOT=$zlib" "-DFREETYPE_BZIP2_ROOT=$bzip2"
           "-DFREETYPE_PNG_ROOT=$png" "-DFREETYPE_BROTLI_ROOT=$brotli")
    if [ "$feature" = rich-final ]; then args+=("-DFREETYPE_HARFBUZZ_ROOT=$hb"); fi
fi
prefix="$out/prefix"
cmake -S "$out/project" -B "$out/build" -G Ninja "${args[@]}" \
    "-DPS4KIT_TOOLCHAIN_SOURCE=$toolchain" "-DFREETYPE_ARCHIVE=$archive" "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libfreetype.a"
test -s "$prefix/include/freetype2/ft2build.h"
test -s "$prefix/share/licenses/freetype/docs/FTL.TXT"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libfreetype.a" > "$out/defined.txt"
for symbol in FT_Init_FreeType FT_New_Face FT_Load_Char FT_Library_Version FT_Get_Char_Index; do
    grep -E " T $symbol$" "$out/defined.txt"
done
# Aucune définition globale zlib concurrente dans aucun profil.
if grep -E ' [TDB] (inflate.*|deflate.*|crc32.*|adler32.*|zlibVersion|gz(open|read|write|close))$' "$out/defined.txt"; then
    echo "Symboles zlib publics concurrents" >&2; exit 1
fi
if [[ "$feature" = rich-* ]]; then
    llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libfreetype.a" > "$out/undefined.txt"
    for symbol in inflate BZ2_bzDecompress png_read_info BrotliDecoderDecompress; do
        grep -E " U $symbol$" "$out/undefined.txt"
    done
    for option in SYSTEM_ZLIB USE_BZIP2 USE_PNG USE_BROTLI; do
        grep -Fx "#define FT_CONFIG_OPTION_$option" "$prefix/include/freetype2/freetype/config/ftoption.h"
    done
    if [ "$feature" = rich-final ]; then
        grep -Fx '#define FT_CONFIG_OPTION_USE_HARFBUZZ' "$prefix/include/freetype2/freetype/config/ftoption.h"
        if grep -Fx '#define FT_CONFIG_OPTION_USE_HARFBUZZ_DYNAMIC' "$prefix/include/freetype2/freetype/config/ftoption.h"; then exit 1; fi
        grep -E ' U hb_[a-z_]+$' "$out/undefined.txt"
        python3 -B "$toolchain/freetype-header-identity.py" "$prefix/include/freetype2" | cmp - "$hb/share/harfbuzz-ft-headers.sha256"
        "$toolchain/package-freetype.sh" "$mode" "$out" "$feature" "$zlib" "$bzip2" "$png" "$brotli" "$hb"
    else
        if grep -E '^#define FT_CONFIG_OPTION_USE_HARFBUZZ' "$prefix/include/freetype2/freetype/config/ftoption.h"; then exit 1; fi
        "$toolchain/package-freetype.sh" "$mode" "$out" "$feature" "$zlib" "$bzip2" "$png" "$brotli"
    fi
else
    "$toolchain/package-freetype.sh" "$mode" "$out"
fi
printf 'Préfixe de travail FreeType : %s\n' "$prefix"
