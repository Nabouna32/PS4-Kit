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
printf '%s  %s\n' 443b05d6cae9ffe934257d350c6fb93a68d0a082503f09030a08f4b32d798dcd "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/nghttp2-1.72.0"
prefix="$out/prefix"
printf '%s  %s\n' 6b94f3abc1aabd0c72a7c7d92a77f79dda7c8a0cb3df839a97890b4116a2de2a "$source/COPYING" | sha256sum -c -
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
    -DENABLE_LIB_ONLY=ON -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON \
    -DENABLE_APP=OFF -DENABLE_HPACK_TOOLS=OFF -DENABLE_EXAMPLES=OFF \
    -DENABLE_HTTP3=OFF -DENABLE_DOC=OFF -DBUILD_TESTING=OFF
cmake --build "$out/build" --target nghttp2_static --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libnghttp2.a"
test -s "$prefix/include/nghttp2/nghttp2.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
pc="$prefix/lib/pkgconfig/libnghttp2.pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
mkdir -p "$prefix/share/licenses"
cp "$source/COPYING" "$prefix/share/licenses/nghttp2-COPYING"
cp "$toolchain/nghttp2Config.cmake" "$prefix/lib/cmake/nghttp2/"
printf '%s\n' "$mode" > "$prefix/share/nghttp2-profile"
cat > "$prefix/share/nghttp2-source.sha256" <<'EOF'
# https://github.com/nghttp2/nghttp2/releases/tag/v1.72.0
# Signature détachée : 516B622918D15C478AB1EA3A5339A2BE82E07DEC
# Clé primaire F4F3B91474D1EB29889BD0EF7E8403D5D673C366, confiance locale non certifiée.
443b05d6cae9ffe934257d350c6fb93a68d0a082503f09030a08f4b32d798dcd  nghttp2-1.72.0.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/nghttp2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/nghttp2-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.72.0 libnghttp2
pkg-config --static --cflags --libs libnghttp2
printf 'Préfixe autonome nghttp2 : %s\n' "$prefix"
