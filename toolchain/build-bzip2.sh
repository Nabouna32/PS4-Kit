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
printf '%s  %s\n' ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269 "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/bzip2-1.0.8"
prefix="$out/prefix"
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
cmake -S "$toolchain/bzip2" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DBZIP2_SOURCE="$source" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include
cmake --build "$out/build" --target bz2 --parallel "${JOBS:-3}"
cmake --install "$out/build"
test -s "$prefix/lib/libbz2.a"
test -s "$prefix/include/bzlib.h"
mkdir -p "$prefix/share/licenses"
printf '%s  %s\n' c6dbbf828498be844a89eaa3b84adbab3199e342eb5cb2ed2f0d4ba7ec0f38a3 "$source/LICENSE" | sha256sum -c -
cp "$source/LICENSE" "$prefix/share/licenses/bzip2-LICENSE"
printf '%s\n' "$mode" > "$prefix/share/bzip2-profile"
cat > "$prefix/share/bzip2-source.sha256" <<'EOF'
# https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
# Signature officielle vérifiée : EC3CFE88F6CA0788774F5C1D1AA44BE649DE760A
ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269  bzip2-1.0.8.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/bzip2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/bzip2-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.0.8 bzip2
pkg-config --static --cflags --libs bzip2
printf 'Préfixe autonome bzip2 : %s\n' "$prefix"
