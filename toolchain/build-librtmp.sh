#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || [ "$#" = 6 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OPENSSL OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 ssl=$4 out=$5
case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 6 ] || exit 2
    zlib=$(realpath -e "$6")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$ssl" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
grep -Fx "$mode" "$ssl/share/openssl-profile"
(cd "$ssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
identity=$(bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib")
printf '%s\n' "$identity" | cmp - "$ssl/share/openssl-zlib.identity"
zlibpc="$zlib/lib/pkgconfig"; zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"
zlibversion=$(sed -n 's/^version //p' <<< "$identity")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}
    opt=-O2
else
    export PS4_KIT_MODE="$mode"
    cc="$sdk/bin/ps4-kit-cc"
    if [ "$mode" = debug ]; then opt=-O0; else opt=-O2; fi
fi
export PKG_CONFIG_LIBDIR="$ssl/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=3.5.10 openssl
pkg-config --exact-version="$zlibversion" zlib
test "$(realpath "$(pkg-config --path openssl)")" = "$(realpath "$ssl/lib/pkgconfig/openssl.pc")"
test "$(realpath "$(pkg-config --path zlib)")" = "$(realpath "$zlibpc/zlib.pc")"
printf '%s  %s\n' 0cba5d49d41b5e35a34ea8230124ed853eeeac19091d17a4188a47c31a17d352 "$archive" | sha256sum -c -
mkdir -p "$out/source"
tar -xf "$archive" -C "$out/source"
printf '%s  %s\n' ab15fd526bd8dd18a9e77ebc139656bf4d33e97fc7238cd11bf60e2b9b8666c6 "$out/source/COPYING" \
    03fe7ca91cc28e99b4003d5b3bd4ce3b084d4c475fdf9975cf0e7fdf4dc739cd "$out/source/librtmp/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$out/source" < "$toolchain/librtmp-2.6-client-profile.patch"
prefix="$out/prefix"
make -C "$out/source/librtmp" -j "${JOBS:-2}" CC="$cc" AR=llvm-ar-${llvm_major} CRYPTO= SHARED=no OPT="$opt" \
    XCFLAGS="-I$ssl/include -I$zlibinc -I$toolchain/../runtime" prefix="$prefix" libdir="$prefix/lib" librtmp.a
make -C "$out/source/librtmp" CC="$cc" AR=llvm-ar-${llvm_major} CRYPTO= SHARED=no OPT="$opt" \
    XCFLAGS="-I$ssl/include -I$zlibinc -I$toolchain/../runtime" prefix="$prefix" libdir="$prefix/lib" install_base
test -s "$prefix/lib/librtmp.a"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/librtmp.a" > "$out/undefined.txt"
if grep -E ' U (RC4|BF_|HMAC_|DH_|MD5_|dlopen|dlsym)' "$out/undefined.txt"; then
    echo "Extension non prévue dans le profil client" >&2; exit 1
fi
for symbol in RAND_bytes SSL_connect SSL_set1_host X509_VERIFY_PARAM_set1_ip_asc; do
    grep -E " U $symbol$" "$out/undefined.txt"
done
