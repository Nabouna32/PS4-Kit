#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 5 ]; then
    echo "Usage: $0 MODE SDK ARCHIVES OUTPUT RUNTIME_PREFIX" >&2
    exit 2
fi
mode=$1 sdk=$2 archives=$3 out=$4 runtime=$5
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$archives" "$out" "$runtime"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
if [ "$mode" = host ]; then [ "$runtime" = "$out/prefix" ]; fi
toolchain=$(cd "$(dirname "$0")" && pwd)
jobs=${JOBS:-3}
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_SYSROOT_DIR
(cd "$archives" && sha256sum -c "$toolchain/tls-sources.sha256")
mkdir -p "$out/work/deps" "$out/work/sources"
work="$out/work"
deps="$work/deps"
sources="$work/sources"
prefix="$out/prefix"
for file in gmp-6.3.0.tar.xz nettle-3.10.2.tar.gz libtasn1-4.21.0.tar.gz libunistring-1.5.tar.xz libidn2-2.3.8.tar.gz; do
    tar -xf "$archives/$file" -C "$sources"
done
if [ "$mode" != host ]; then
    # Les trois éditions Gnulib ont le même détecteur qui mélange le préprocesseur Orbis et les options -W.
    python3 "$toolchain/filter-gnulib-warning-flags.py" \
        "$sources/libtasn1-4.21.0/configure" \
        "$sources/libunistring-1.5/configure" \
        "$sources/libidn2-2.3.8/configure"
    patch -d "$sources/libunistring-1.5" -p1 < "$toolchain/libunistring-1.5-orbis-locale.patch"
fi
gnu_args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major} CFLAGS="-O2 -g"
else
    export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++" CFLAGS="-O2 -g"
    [ "$mode" != debug ] || export CFLAGS="-O0 -g"
    gnu_args+=(--build="$(gcc -dumpmachine)" --host=x86_64-pc-freebsd12)
fi
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$deps/lib/pkgconfig"
export CPPFLAGS="-I$deps/include" LDFLAGS="-L$deps/lib"
build_dep() (
    local name=$1
    shift
    cd "$sources/$name"
    ./configure "${gnu_args[@]}" --prefix="$deps" --libdir="$deps/lib" --enable-static --disable-shared "$@"
    if [ "$name" = libunistring-1.5 ]; then
        make -C lib -j"$jobs"
        make -C lib install
    else
        make -j"$jobs"
        make install
    fi
)
build_dep gmp-6.3.0
build_dep nettle-3.10.2
build_dep libtasn1-4.21.0 --disable-doc
if [ "$mode" != host ]; then
    # Le générateur ASN.1 doit être exécutable par l'hôte ; jamais de binaire Orbis sur l'hôte.
    mkdir "$work/host-tools"
    tar -xf "$archives/libtasn1-4.21.0.tar.gz" -C "$work/host-tools"
    (
        cd "$work/host-tools/libtasn1-4.21.0"
        unset PS4_KIT_MODE
        export CC=clang-${llvm_major} CXX=clang++-${llvm_major} CFLAGS="-O2" CPPFLAGS= LDFLAGS= PKG_CONFIG_LIBDIR="$work/host-tools/pkgconfig"
        ./configure --prefix="$work/host-tools" --enable-static --disable-shared --disable-doc
        make -j"$jobs"
    )
    export PATH="$work/host-tools/libtasn1-4.21.0/src:$PATH"
else
    export PATH="$deps/bin:$PATH"
fi
command -v asn1Parser
asn1Parser --version | grep -F "4.21.0"
if [ "$mode" != host ]; then
    CPPFLAGS="$CPPFLAGS -D_THREAD_SAFE" build_dep libunistring-1.5
else
    build_dep libunistring-1.5
fi
build_dep libidn2-2.3.8 --disable-doc --with-libunistring-prefix="$deps"
grep -Fx "#define HAVE_LIBUNISTRING 1" "$sources/libidn2-2.3.8/config.h"
"$toolchain/build-gnutls-static.sh" "$mode" "$sdk" "$archives/gnutls-3.8.14.tar.xz" "$archives/p11-kit-0.26.6.tar.xz" "$work/core" "$runtime" "$deps" "$deps" "$deps" "$deps"
mkdir "$prefix"
cp -a "$work/core/prefix/." "$prefix/"
cp -a "$deps/include/." "$prefix/include/"
for lib in gmp nettle hogweed tasn1 unistring idn2; do
    cp "$deps/lib/lib$lib.a" "$prefix/lib/"
done
for name in gmp-6.3.0 nettle-3.10.2 libtasn1-4.21.0 libunistring-1.5 libidn2-2.3.8; do
    mkdir "$prefix/share/licenses/$name"
    cp "$sources/$name"/COPYING* "$prefix/share/licenses/$name/"
done
# .pc sans les chemins du build ; le préfixe de données PKCS#11 est indépendant.
pc="$prefix/lib/pkgconfig"
for file in "$pc/p11-kit-1.pc" "$pc/gnutls.pc"; do
    sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e "s|-L$deps/lib ||g" "$file"
done
make_pc() {
    local file=$1 version=$2 description=$3 libs=$4 requires=$5 private=$6
    cat > "$pc/$file.pc" <<EOF
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: $file
Description: $description
Version: $version
Libs: -L\${libdir} $libs
Requires.private: $requires
Libs.private: $private
Cflags: -I\${includedir}
EOF
}
make_pc gmp 6.3.0 'GNU MP' '-lgmp' '' ''
make_pc nettle 3.10.2 'Nettle' '-lnettle' '' ''
make_pc hogweed 3.10.2 'Hogweed' '-lhogweed' 'nettle, gmp' ''
make_pc libtasn1 4.21.0 'libtasn1' '-ltasn1' '' ''
make_pc libunistring 1.5 'GNU libunistring' '-lunistring' '' ''
make_pc libidn2 2.3.8 'GNU libidn2' '-lidn2' 'libunistring' '-pthread'
cp "$toolchain/tls-sources.sha256" "$prefix/share/"
cp "$toolchain/p11-kit-0.26.6-static.patch" "$toolchain/gnutls-3.8.14-warning-flags.patch" "$toolchain/filter-gnulib-warning-flags.py" "$toolchain/libunistring-1.5-orbis-locale.patch" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/tls-profile"
printf '%s\n' "$runtime" > "$prefix/share/tls-runtime-prefix"
export PKG_CONFIG_LIBDIR="$pc"
pkg-config --exact-version=3.8.14 gnutls
flags=$(pkg-config --static --cflags --libs gnutls)
[[ "$flags" != *"$work"* ]] || { echo "Métadonnées dépendantes du build" >&2; exit 1; }
printf '%s\n' "$flags"
(
    cd "$prefix"
    find . -type f ! -path './share/tls-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/tls-artifacts.sha256
)
printf 'Préfixe autonome : %s\n' "$prefix"
