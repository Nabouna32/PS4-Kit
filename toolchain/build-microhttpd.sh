#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 5 ]; then
    echo "Usage: $0 MODE SDK ARCHIVE TLS_PREFIX OUTPUT" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 tls=$4 out=$5
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$archive" "$tls" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
printf '%s  %s\n' f227a044b75688e449b58ddedf0582255cc562899ff69f173a8ef76439744b4e "$archive" | sha256sum -c -
test "$(cat "$tls/share/tls-profile")" = "$mode"
(cd "$tls" && sha256sum --quiet -c share/tls-artifacts.sha256)
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$tls/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=3.8.14 gnutls
export GNUTLS_CFLAGS="$(pkg-config --static --cflags gnutls)"
export GNUTLS_LIBS="-Wl,--start-group $(pkg-config --static --libs gnutls) -Wl,--end-group"
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CFLAGS="-O2 -g"
else
    export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++" AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major} CFLAGS="-O2 -g"
    [ "$mode" != debug ] || export CFLAGS="-O0 -g"
    args+=(--build="$(gcc -dumpmachine)" --host=x86_64-pc-freebsd12 --enable-epoll=no --enable-itc=socketpair --enable-poll=yes)
fi
mkdir -p "$out/build"
tar -xf "$archive" -C "$out"
source="$out/libmicrohttpd-1.0.11"
prefix="$out/prefix"
(
    cd "$out/build"
    "$source/configure" "${args[@]}" --prefix="$prefix" --libdir="$prefix/lib" --enable-static --disable-shared --enable-https=yes --enable-bauth --enable-dauth --with-threads=posix --disable-doc --disable-examples --disable-tools --disable-curl
    for feature in HTTPS_SUPPORT BAUTH_SUPPORT DAUTH_SUPPORT MHD_USE_POSIX_THREADS; do
        grep -Fx "#define $feature 1" MHD_config.h
    done
    if [ "$mode" != host ]; then
        grep -Fx '#define _MHD_ITC_SOCKETPAIR 1' MHD_config.h
        grep -Fx '#define HAVE_POLL 1' MHD_config.h
    fi
    make -j"${JOBS:-3}" -C src/microhttpd
)
mkdir -p "$prefix/include" "$prefix/lib/pkgconfig" "$prefix/share/licenses"
cp "$out/build/src/microhttpd/.libs/libmicrohttpd.a" "$prefix/lib/"
cp "$source/src/include/microhttpd.h" "$prefix/include/"
cp "$source/COPYING" "$prefix/share/licenses/libmicrohttpd-COPYING"
cat > "$prefix/lib/pkgconfig/libmicrohttpd.pc" <<EOF
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: libmicrohttpd
Description: GNU libmicrohttpd HTTPS statique (PS4 Kit)
Version: 1.0.11
Libs: -L\${libdir} -lmicrohttpd
Requires.private: gnutls = 3.8.14
Libs.private: -pthread
Cflags: -I\${includedir}
EOF
printf '%s\n' "$mode" > "$prefix/share/microhttpd-profile"
sha256sum "$tls/share/tls-artifacts.sha256" | cut -d' ' -f1 > "$prefix/share/tls-manifest.sha256"
cat > "$prefix/share/microhttpd-source.sha256" <<EOF
# https://ftp.gnu.org/gnu/libmicrohttpd/libmicrohttpd-1.0.11.tar.gz
# Signature GNU vérifiée : D8423BCB326C7907033929C7939E6BE1E29FC3CC
f227a044b75688e449b58ddedf0582255cc562899ff69f173a8ef76439744b4e  libmicrohttpd-1.0.11.tar.gz
EOF
(
    cd "$prefix"
    find . -type f ! -path './share/microhttpd-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/microhttpd-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$tls/lib/pkgconfig"
pkg-config --exact-version=1.0.11 libmicrohttpd
pkg-config --static --cflags --libs libmicrohttpd
printf 'Préfixe autonome HTTP/HTTPS : %s\n' "$prefix"
