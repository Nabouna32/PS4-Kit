#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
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
printf '%s  %s\n' 113b9685dfc14dd2f3360d077283266eec2fbdfb0fe3e5600f11be151da0d68e "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/brotli-db24a98aed38a16de78cc05ca15cdd8dc2a0d92d"
prefix="$out/prefix"
printf '%s  %s\n' 3d180008e36922a4e8daec11c34c7af264fed5962d07924aea928c38e8663c94 "$source/LICENSE" | sha256sum -c -
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
else
    export PS4_KIT_MODE="$mode"
    args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DBUILD_SHARED_LIBS=OFF -DBROTLI_BUILD_FOR_PACKAGE=OFF -DBROTLI_BUILD_TOOLS=OFF \
    -DBROTLI_DISABLE_TESTS=ON -DBROTLI_BUNDLED_MODE=OFF
cmake --build "$out/build" --target brotlienc brotlidec brotlicommon --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
for name in brotlicommon brotlidec brotlienc; do
    test -s "$prefix/lib/lib$name.a"
    pc="$prefix/lib/pkgconfig/lib$name.pc"
    sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
        -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
done
test -s "$prefix/include/brotli/decode.h"
test -s "$prefix/include/brotli/encode.h"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/brotli"
cp "$source/LICENSE" "$prefix/share/licenses/brotli-LICENSE"
cp "$toolchain/brotli-config.cmake" "$toolchain/brotli-config-version.cmake" "$prefix/lib/cmake/brotli/"
printf '%s\n' "$mode" > "$prefix/share/brotli-profile"
cat > "$prefix/share/brotli-source.sha256" <<'EOF'
# https://github.com/google/brotli/releases/tag/v1.2.1
# https://codeload.github.com/google/brotli/tar.gz/db24a98aed38a16de78cc05ca15cdd8dc2a0d92d
# Commit non signé, aucun asset source signé.
113b9685dfc14dd2f3360d077283266eec2fbdfb0fe3e5600f11be151da0d68e  brotli-db24a98.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/brotli-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/brotli-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
for name in brotlicommon brotlidec brotlienc; do
    pkg-config --exact-version=1.2.1 "lib$name"
done
pkg-config --static --cflags --libs libbrotlienc libbrotlidec
printf 'Préfixe autonome Brotli : %s\n' "$prefix"
