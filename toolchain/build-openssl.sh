#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
if [ "$#" != 5 ]; then
    echo "Usage: $0 MODE SDK ARCHIVE OUTPUT RUNTIME_PREFIX" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 out=$4 runtime=$5
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$archive" "$out" "$runtime"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
printf '%s  %s\n' 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03 "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out/build"
tar -xf "$archive" -C "$out"
source="$out/openssl-3.5.10"
prefix="$out/prefix"
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-22
    target=linux-x86_64
    flags=--release
    pkg-config --exists zlib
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
export AR=llvm-ar-22 RANLIB=llvm-ranlib-22 NM=llvm-nm-22
(
    cd "$out/build"
    perl "$source/Configure" "$target" "$flags" --prefix="$prefix" --openssldir="$runtime" --libdir=lib \
        no-shared no-module no-dso no-async no-devcryptoeng no-tests no-apps zlib
    for feature in OPENSSL_NO_DSO OPENSSL_NO_ASYNC; do
        grep -E "define $feature([[:space:]]|$)" include/openssl/configuration.h
    done
    make -j"${JOBS:-3}" build_libs
    make install_dev
)
test -s "$prefix/lib/libcrypto.a"
test -s "$prefix/lib/libssl.a"
test -s "$prefix/include/openssl/ssl.h"
for name in openssl libssl libcrypto; do
    pc="$prefix/lib/pkgconfig/$name.pc"
    grep -Fx "prefix=$prefix" "$pc"
    sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
done
# libcrypto BIO utilise getaddrinfo : la libc Orbis appelle sceNetGetDnsInfo.
if [ "$mode" != host ]; then
    llvm-readelf-22 --dyn-syms "$sdk/lib/libSceNet.so" | grep -E '[[:space:]]sceNetGetDnsInfo$'
    pc="$prefix/lib/pkgconfig/libcrypto.pc"
    grep -Fx 'Libs.private: -lz -pthread' "$pc"
    sed -i 's/^Libs.private: -lz -pthread$/Libs.private: -lz -pthread -lSceNet/' "$pc"
    config="$prefix/lib/cmake/OpenSSL/OpenSSLConfig.cmake"
    grep -Fx '  set(OPENSSL_LIBCRYPTO_DEPENDENCIES -lz -pthread)' "$config"
    sed -i 's/^  set(OPENSSL_LIBCRYPTO_DEPENDENCIES -lz -pthread)$/  set(OPENSSL_LIBCRYPTO_DEPENDENCIES -lz -pthread -lSceNet)/' "$config"
fi
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses"
printf '%s  %s\n' 7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a "$source/LICENSE.txt" | sha256sum -c -
cp "$source/LICENSE.txt" "$prefix/share/licenses/OpenSSL-LICENSE.txt"
printf '%s\n' "$mode" > "$prefix/share/openssl-profile"
printf '%s\n' "$runtime" > "$prefix/share/openssl-runtime-prefix"
cat > "$prefix/share/openssl-source.sha256" <<'EOF'
# https://github.com/openssl/openssl/releases/tag/openssl-3.5.10
# Signature officielle vérifiée : B146647E45A7B33947AB226B2A2C87D161692D40
809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03  openssl-3.5.10.tar.gz
EOF
if [ "$mode" != host ]; then
    cp "$toolchain/openssl-3.5.10-orbis-strerror.patch" "$prefix/share/"
fi
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/openssl-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/openssl-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=3.5.10 openssl
pkg-config --static --cflags --libs openssl
printf 'Préfixe autonome OpenSSL : %s\n' "$prefix"
