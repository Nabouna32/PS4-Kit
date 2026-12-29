#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 5 ] && [ "$#" != 6 ]; then
    echo "Usage: $0 MODE SDK ARCHIVE OUTPUT RUNTIME_PREFIX [HOST_ZLIB_PREFIX]" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 out=$4 runtime=$5
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 6 ] || { echo "Préfixe zlib hôte explicite requis" >&2; exit 2; }
    zlib=$(realpath -e "$6")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$out" "$runtime"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
python3 -B -c 'import posixpath,sys; p=sys.argv[1]; sys.exit(0 if p.startswith("/") and not p.startswith("//") and p!="/" and posixpath.normpath(p)==p else 2)' "$runtime" || {
    echo "Préfixe runtime absolu normalisé et distinct de la racine requis" >&2; exit 2;
}
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
printf '%s  %s\n' 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03 "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out/build"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
zlibversion=$(sed -n 's/^version //p' "$out/zlib-identity")
test -n "$zlibversion"
tar -xf "$archive" -C "$out"
source="$out/openssl-3.5.10"
prefix="$out/prefix"
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major}
    target=linux-x86_64
    flags=--release
    test -s "$zlib/lib/libz.a"
else
    export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc"
    target=BSD-x86_64
    flags="--$mode"
    test -s "$sdk/lib/libz.a"
    test -s "$sdk/include/zlib.h"
    cat > "$out/strerror.c" <<'EOF'
#ifndef __ORBIS__
#error SDK Orbis requis
#endif
#include <string.h>
int (*ps4kit_strerror_probe)(int, char *, size_t) = strerror_r;
EOF
    "$CC" -D_GNU_SOURCE -Werror=incompatible-pointer-types -c "$out/strerror.c" -o "$out/strerror.o"
    patch -d "$source" -p1 < "$toolchain/openssl-3.5.10-orbis-strerror.patch"
fi
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
(
    cd "$out/build"
    perl "$source/Configure" "$target" "$flags" --prefix="$runtime" --openssldir="$runtime" --libdir=lib \
        no-shared no-module no-dso no-async no-devcryptoeng no-tests no-apps zlib \
        "--with-zlib-include=$zlib/include" "--with-zlib-lib=$zlib/lib"
    for feature in OPENSSL_NO_DSO OPENSSL_NO_ASYNC; do
        grep -E "define $feature([[:space:]]|$)" include/openssl/configuration.h
    done
    make -j"${JOBS:-3}" build_libs
    make DESTDIR="$out/stage" install_dev
)
"$toolchain/package-openssl.sh" "$mode" "$sdk" "$out" "$runtime" "$zlib"
