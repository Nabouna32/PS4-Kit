#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || [ "$#" = 6 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE LIBXML2 OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 xml=$4 out=$5
case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 6 ] || exit 2
    zlib=$(realpath -e "$6")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$xml" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
grep -Fx "$mode" "$xml/share/libxml2-profile"
(cd "$xml"; sha256sum --quiet -c share/libxml2-artifact*.sha256)
test -s "$xml/share/libxml2-2.15.4-explicit-catalog.patch"
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release
          "-DCMAKE_C_FLAGS=-ffile-prefix-map=$out=/ps4-kit/libxslt-build")
else
    export PS4_KIT_MODE="$mode"
    args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
fi
zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"; zlibpc="$zlib/lib/pkgconfig"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$xml/share/libxml2-zlib.identity"
export PKG_CONFIG_LIBDIR="$xml/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=2.15.4 libxml-2.0
test "$(realpath "$(pkg-config --path libxml-2.0)")" = "$(realpath "$xml/lib/pkgconfig/libxml-2.0.pc")"
printf '%s  %s\n' 9acfe68419c4d06a45c550321b3212762d92f41465062ca4ea19e632ee5d216e "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libxslt-1.1.45"; prefix="$out/prefix"
printf '%s  %s\n' 7e48e290b6bfccc2ec1b297023a1d77f2fd87417f71fbb9f50aabef40a851819 "$source/Copyright" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libxslt-1.1.45-explicit-io.patch"
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    "-DCMAKE_INSTALL_PREFIX=$prefix" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DBUILD_SHARED_LIBS=OFF -DLIBXSLT_WITH_PROGRAMS=OFF -DLIBXSLT_WITH_TESTS=OFF -DLIBXSLT_WITH_PYTHON=OFF \
    -DLIBXSLT_WITH_MODULES=OFF -DLIBXSLT_WITH_CRYPTO=OFF -DLIBXSLT_WITH_THREADS=ON -DLIBXSLT_WITH_PROFILER=ON \
    "-DLibXml2_DIR=$xml/lib/cmake/libxml2" "-DLIBXML2_ZLIB_LIBRARY=$zliblib" "-DLIBXML2_ZLIB_HEADER_DIR=$zlibinc"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libxslt.a" && test -s "$prefix/lib/libexslt.a"
"$toolchain/package-libxslt.sh" "$mode" "$sdk" "$xml" "$out" "$zlib"
