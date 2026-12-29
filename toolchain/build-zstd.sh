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
printf '%s  %s\n' 2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8 "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/zstd-1.6.0"
prefix="$out/prefix"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
else
    export PS4_KIT_MODE="$mode"
    # OpenOrbis create-fself ne résout pas les imports faibles optionnels de traces.
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_C_FLAGS=-DZSTD_TRACE=0")
    build_type="${mode^}"
fi
cmake -S "$source/build/cmake" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DBUILD_SHARED_LIBS=OFF -DZSTD_BUILD_STATIC=ON -DZSTD_BUILD_SHARED=OFF \
    -DZSTD_MULTITHREAD_SUPPORT=ON -DZSTD_LEGACY_SUPPORT=OFF \
    -DZSTD_BUILD_COMPRESSION=ON -DZSTD_BUILD_DECOMPRESSION=ON -DZSTD_BUILD_DICTBUILDER=ON \
    -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_TESTS=OFF -DZSTD_BUILD_CONTRIB=OFF \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include
cmake --build "$out/build" --target libzstd_static --parallel "${JOBS:-3}"
cmake --install "$out/build"
test -s "$prefix/lib/libzstd.a"
if [ "$mode" != host ]; then
    llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libzstd.a" > "$out/zstd-undefined.txt"
    if grep -E '[[:space:]]ZSTD_trace_' "$out/zstd-undefined.txt"; then
        echo "Imports de traces non résolus : export refusé" >&2
        exit 1
    fi
fi
test -s "$prefix/include/zstd.h"
test -s "$prefix/include/zdict.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
pc="$prefix/lib/pkgconfig/libzstd.pc"
grep -Fx "prefix=$prefix" "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
grep -Fq 'find_dependency(Threads)' "$prefix/lib/cmake/zstd/zstdConfig.cmake"
mkdir -p "$prefix/share/licenses"
printf '%s  %s\n' 7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8 "$source/LICENSE" | sha256sum -c -
cp "$source/LICENSE" "$prefix/share/licenses/zstd-LICENSE"
printf '%s\n' "$mode" > "$prefix/share/zstd-profile"
cat > "$prefix/share/zstd-source.sha256" <<'EOF'
# https://github.com/meta/zstd/releases/tag/v1.6.0
# Signature détachée : 4EF4AC63455FC9F4545D9B7DEF8FE99528B52FFD (confiance locale non certifiée)
2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8  zstd-1.6.0.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/zstd-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/zstd-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.6.0 libzstd
pkg-config --static --cflags --libs libzstd
printf 'Préfixe autonome Zstandard : %s\n' "$prefix"
