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
printf '%s  %s\n' 7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789 "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/xz-5.8.5"
prefix="$out/prefix"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
    args+=(-DXZ_TOOL_SCRIPTS=OFF)
else
    export PS4_KIT_MODE="$mode"
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DBUILD_SHARED_LIBS=OFF -DXZ_THREADS=posix -DXZ_NLS=OFF \
    -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF -DXZ_TOOL_LZMAINFO=OFF \
    -DXZ_TOOL_XZ=OFF -DXZ_DOC=OFF \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include
cmake --build "$out/build" --target liblzma --parallel "${JOBS:-3}"
cmake --install "$out/build" --component liblzma_Development
test -s "$prefix/lib/liblzma.a"
test -s "$prefix/include/lzma.h"
pc="$prefix/lib/pkgconfig/liblzma.pc"
grep -Fx "prefix=$prefix" "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
grep -Fq 'find_dependency(Threads)' "$prefix/lib/cmake/liblzma/liblzma-config.cmake"
mkdir -p "$prefix/share/licenses"
printf '%s  %s\n' 0b01625d853911cd0e2e088dcfb743261034a091bb379246cb25a14cc4c74bf1 "$source/COPYING.0BSD" | sha256sum -c -
cp "$source/COPYING.0BSD" "$prefix/share/licenses/liblzma-COPYING.0BSD"
printf '%s\n' "$mode" > "$prefix/share/xz-profile"
cat > "$prefix/share/xz-source.sha256" <<'EOF'
# https://github.com/tukaani-project/xz/releases/tag/v5.8.5
# Signature officielle vérifiée : 3690C240CE51B4670D30AD1C38EE757D69184620
7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789  xz-5.8.5.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/xz-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/xz-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=5.8.5 liblzma
pkg-config --static --cflags --libs liblzma
printf 'Préfixe autonome liblzma : %s\n' "$prefix"
