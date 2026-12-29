#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
# Construit un paquet statique isolé ; ne modifie jamais le SDK.
if [ "$#" != 10 ]; then
    echo "Usage: $0 MODE SDK GNUTLS_TAR P11_TAR OUTPUT RUNTIME_PREFIX CRYPTO_PREFIX ASN1_PREFIX UNISTRING_PREFIX IDN2_PREFIX" >&2
    exit 2
fi
mode=$1 sdk=$2 gnutls_tar=$3 p11_tar=$4 out=$5 runtime=$6 crypto=$7 asn1=$8 text=$9 idn=${10}
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$gnutls_tar" "$p11_tar" "$out" "$runtime" "$crypto" "$asn1" "$text" "$idn"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
if [ "$mode" = host ]; then [ ! -e "$runtime" ]; fi
toolchain=$(cd "$(dirname "$0")" && pwd)
for name in gnutls-3.8.14.tar.xz p11-kit-0.26.6.tar.xz; do
    archive="$gnutls_tar"
    [ "$name" != p11-kit-0.26.6.tar.xz ] || archive="$p11_tar"
    digest=$(awk -v name="$name" '$2 == name {print $1}' "$toolchain/tls-sources.sha256")
    printf '%s  %s\n' "$digest" "$archive" | sha256sum -c -
done
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$crypto/lib/pkgconfig:$asn1/lib/pkgconfig:$text/lib/pkgconfig:$idn/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
for dep in 'gmp=6.3.0' 'nettle=3.10.2' 'hogweed=3.10.2' 'libtasn1=4.21.0' 'libidn2=2.3.8'; do
    pkg-config --exact-version="${dep#*=}" "${dep%=*}"
done
grep -Eq '^#define[[:space:]]+_LIBUNISTRING_VERSION[[:space:]]+0x010500$' "$text/include/unistring/version.h"
for archive in "$crypto/lib/libgmp.a" "$crypto/lib/libnettle.a" "$crypto/lib/libhogweed.a" "$asn1/lib/libtasn1.a" "$text/lib/libunistring.a" "$idn/lib/libidn2.a"; do test -f "$archive"; done
command -v asn1Parser
mkdir -p "$out"
tar -xf "$gnutls_tar" -C "$out"
tar -xf "$p11_tar" -C "$out"
p11src="$out/p11-kit-0.26.6" gnusrc="$out/gnutls-3.8.14" prefix="$out/prefix" p11build="$out/p11-build" gnubuild="$out/gnutls-build"
patch -d "$p11src" -p1 < "$toolchain/p11-kit-0.26.6-static.patch"
patch -d "$gnusrc" -p1 < "$toolchain/gnutls-3.8.14-warning-flags.patch"
meson_args=()
gnu_args=()
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CFLAGS="-O2 -g"
    meson_args+=(--buildtype=debug)
else
    export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++" AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
    cat > "$out/cross.ini" <<EOF
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
pkg-config = 'pkgconf'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = '$asn1/lib/pkgconfig'
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
EOF
    meson_args+=(--cross-file "$out/cross.ini" --buildtype="$mode")
    gnu_args+=(--build="$(gcc -dumpmachine)" --host=x86_64-pc-freebsd12)
    export CFLAGS="-O2 -g"
    [ "$mode" != debug ] || export CFLAGS="-O0 -g"
fi
meson setup "$p11build" "$p11src" --prefix "$runtime" "${meson_args[@]}" -Dlibdir=lib -Ddefault_library=static -Dlibffi=disabled -Dtrust_module=enabled -Dps4kit_static_trust=true -Dsystemd=disabled -Dbash_completion=disabled -Dtest=false -Duser_config="$runtime/empty-user" -Dtrust_paths="$runtime/share/anchors/root.pem" --wrap-mode=nodownload
ninja -C "$p11build" -j2 p11-kit/libps4kit-p11.a trust/libps4kit-trust.a p11-kit/libp11-kit-internal.a common/libp11-common.a common/libp11-library.a common/libp11-asn1.a trust/liblibtrust-data.a
mkdir -p "$prefix/include/p11-kit" "$prefix/include/gnutls" "$prefix/lib/pkgconfig" "$prefix/etc/pkcs11/modules" "$prefix/share/p11-kit/modules" "$prefix/share/anchors" "$prefix/empty-user" "$prefix/share/licenses"
cp "$p11src/common/"{pkcs11,pkcs11x}.h "$prefix/include/p11-kit/"
cp "$p11src/p11-kit/"{p11-kit,deprecated,uri,iter,pin,remote}.h "$p11build/p11-kit/version.h" "$prefix/include/p11-kit/"
(
cd "$p11build"
llvm-ar-${llvm_major} -M <<EOF
CREATE $out/p11-combined.a
ADDLIB p11-kit/libps4kit-p11.a
ADDLIB trust/libps4kit-trust.a
ADDLIB p11-kit/libp11-kit-internal.a
ADDLIB common/libp11-common.a
ADDLIB common/libp11-library.a
ADDLIB common/libp11-asn1.a
ADDLIB trust/liblibtrust-data.a
SAVE
END
EOF
)
python3 "$toolchain/namespace-p11kit-static.py" "$out/p11-combined.a" "$p11src/p11-kit/libp11-kit.map" "$prefix/lib/libp11-kit.a"
cat > "$prefix/lib/pkgconfig/p11-kit-1.pc" <<EOF
prefix=$prefix
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: p11-kit
Description: PS4 Kit static PKCS#11 local trust composition
Version: 0.26.6
Libs: -L\${libdir} -Wl,--whole-archive -lp11-kit -Wl,--no-whole-archive
Requires.private: libtasn1
Libs.private: -ldl -pthread
Cflags: -I\${includedir}
EOF
printf 'user-config: none\n' > "$prefix/etc/pkcs11/pkcs11.conf"
printf 'module: ps4kit:trust\ntrust-policy: yes\ncritical: yes\n' > "$prefix/share/p11-kit/modules/ps4kit-trust.module"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$PKG_CONFIG_LIBDIR"
export CPPFLAGS="-I$prefix/include -I$crypto/include -I$asn1/include -I$text/include -I$idn/include"
export LDFLAGS="-L$prefix/lib -L$crypto/lib -L$asn1/lib -L$text/lib -L$idn/lib"
export LIBS="-lunistring"
mkdir "$gnubuild"
(
cd "$gnubuild"
"$gnusrc/configure" "${gnu_args[@]}" --prefix="$prefix" --libdir="$prefix/lib" --disable-shared --enable-static --disable-doc --disable-tools --disable-tests --disable-cxx --disable-nls --disable-libdane --without-tpm --without-tpm2 --without-zlib --without-brotli --without-zstd --with-p11-kit --with-default-trust-store-pkcs11=pkcs11: --without-default-trust-store-file
grep -Fx '#define ENABLE_PKCS11 1' config.h
grep -Fx '#define DEFAULT_TRUST_STORE_PKCS11 "pkcs11:"' config.h
grep -Fx '#define HAVE_LIBIDN2 1' config.h
grep -Fx '/* #undef DEFAULT_TRUST_STORE_FILE */' config.h
grep -Fx '/* #undef DEFAULT_TRUST_STORE_DIR */' config.h
make -j"${JOBS:-3}"
)
cp "$gnubuild/lib/.libs/libgnutls.a" "$prefix/lib/"
for header in "$gnusrc/lib/includes/gnutls/"*.h; do
    [ "$(basename "$header")" = gnutlsxx.h ] || cp "$header" "$prefix/include/gnutls/"
done
cp "$gnubuild/lib/includes/gnutls/gnutls.h" "$prefix/include/gnutls/"
cat > "$prefix/lib/pkgconfig/gnutls.pc" <<EOF
prefix=$prefix
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: GnuTLS
Description: PS4 Kit static GnuTLS transport security library
Version: 3.8.14
Libs: -L\${libdir} -lgnutls
Requires.private: p11-kit-1, hogweed, nettle, gmp, libtasn1, libidn2
Libs.private: -L$text/lib -lunistring -ldl -pthread -lm
Cflags: -I\${includedir}
EOF
cp "$p11src/COPYING" "$prefix/share/licenses/p11-kit-COPYING"
cp "$gnusrc/COPYING" "$prefix/share/licenses/gnutls-COPYING"
cp "$gnusrc/COPYING.LESSERv2" "$prefix/share/licenses/gnutls-COPYING.LESSERv2"
printf 'Paquet statique : %s\n' "$prefix"
