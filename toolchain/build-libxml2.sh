#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 4 ] || [ "$#" = 5 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$5")
else
    [ "$#" = 4 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
printf '%s  %s\n' 98087fd181d9070724f3fbc65c7377db03038eb92bd882374daff44940138821 "$archive" | sha256sum -c -
mkdir -p "$out"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"; zlibpc="$zlib/lib/pkgconfig"
zlibversion=$(sed -n 's/^version //p' "$out/zlib-identity")
tar -xf "$archive" -C "$out"
source="$out/libxml2-2.15.4"
prefix="$out/prefix"
printf '%s  %s\n' 5d4873884a890122a4b9b20ad56ac6f7da1d796a5bfcf04a427970ac96217626 "$source/Copyright" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libxml2-2.15.4-entropy.patch"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libxml2-2.15.4-explicit-catalog.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    args+=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release)
else
    export PS4_KIT_MODE="$mode"
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
    # FindIconv ne sonde pas libc sous CMAKE_SYSTEM_NAME=Generic.
    # Vérifier réellement les trois fonctions avec le pilote Orbis avant
    # de déclarer ce résultat au module CMake (aucune exécution cible).
    cat > "$out/iconv-probe.c" <<'PROBE'
#include <iconv.h>
#include <stddef.h>
int main(void) {
    char input[] = "x", output[8];
    char *in = input, *out = output;
    size_t il = 1, ol = sizeof(output);
    iconv_t cd = iconv_open("UTF-8", "ISO-8859-1");
    if (cd == (iconv_t)-1) return 1;
    size_t rc = iconv(cd, &in, &il, &out, &ol);
    return iconv_close(cd) || rc == (size_t)-1;
}
PROBE
    "$sdk/bin/ps4-kit-cc" -Werror "$out/iconv-probe.c" -Wl,-t -o "$out/iconv-probe" > "$out/iconv-link.trace" 2>&1
    grep -F "$sdk/lib/libc.a" "$out/iconv-link.trace"
    args+=(-DIconv_IS_BUILT_IN=TRUE)
fi
test -s "$zliblib"
export PKG_CONFIG_LIBDIR="$zlibpc"
pkg-config --exact-version="$zlibversion" zlib
test "$(realpath "$(pkg-config --path zlib)")" = "$(realpath "$zlibpc/zlib.pc")"
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    "-DCMAKE_INSTALL_PREFIX=$prefix" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DBUILD_SHARED_LIBS=OFF -DLIBXML2_WITH_PROGRAMS=OFF -DLIBXML2_WITH_TESTS=OFF \
    -DLIBXML2_WITH_DOCS=OFF -DLIBXML2_WITH_PYTHON=OFF -DLIBXML2_WITH_MODULES=OFF \
    -DLIBXML2_WITH_HTTP=OFF -DLIBXML2_WITH_ICU=OFF -DLIBXML2_WITH_ICONV=ON \
    -DLIBXML2_WITH_THREADS=ON -DLIBXML2_WITH_TLS=OFF -DLIBXML2_WITH_LEGACY=OFF \
    -DLIBXML2_WITH_ZLIB=ON -DLIBXML2_WITH_SCHEMATRON=ON -DLIBXML2_WITH_XINCLUDE=ON \
    -DLIBXML2_WITH_SCHEMAS=ON -DLIBXML2_WITH_RELAXNG=ON -DLIBXML2_WITH_XPATH=ON \
    -DLIBXML2_WITH_HTML=ON -DLIBXML2_WITH_WRITER=ON -DLIBXML2_WITH_READER=ON \
    -DLIBXML2_WITH_CATALOG=ON -DLIBXML2_WITH_VALID=ON -DLIBXML2_WITH_C14N=ON \
    "-DZLIB_LIBRARY=$zliblib" "-DZLIB_LIBRARY_RELEASE=$zliblib" "-DZLIB_LIBRARY_DEBUG=$zliblib" \
    "-DZLIB_INCLUDE_DIR=$zlibinc"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libxml2.a"
grep -Fx '#define HAVE_DECL_GETENTROPY 1' "$out/build/config.h"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libxml2.a" > "$out/undefined.txt"
grep -E ' U getentropy$' "$out/undefined.txt"
if grep -E ' U (dlopen|dlsym|dlclose)$' "$out/undefined.txt"; then exit 1; fi
printf 'Préfixe de travail libxml2 : %s\n' "$prefix"
"$toolchain/package-libxml2.sh" "$mode" "$sdk" "$out" "$zlib"
