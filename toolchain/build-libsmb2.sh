#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || [ "$#" = 6 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OPENSSL_PREFIX OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 openssl=$4 out=$5
case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 6 ] || exit 2
    zlib=$(realpath -e "$6")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$openssl" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
printf '%s  %s\n' b5a55dd1597f1de81f927015cf4cb865fe58ea48d80a0a6006f74c94eb915e29 "$archive" | sha256sum -c -
grep -Fx "$mode" "$openssl/share/openssl-profile"
(cd "$openssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$openssl/share/openssl-zlib.identity"
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libsmb2-62a861a043fadb69ee375464efb17e94099f8f76"
prefix="$out/prefix"
printf '%s  %s\n' fd87b0d474243809ec4b41c6c8e4a6563c143e5c1e1f4039adc54c0151babf76 "$source/COPYING" \
    dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551 "$source/LICENCE-LGPL-2.1.txt" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libsmb2-7.0.0-security.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
    args+=("-DZLIB_ROOT=$zlib")
else
    export PS4_KIT_MODE="$mode"
    args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DBUILD_SHARED_LIBS=OFF -DENABLE_EXAMPLES=OFF -DENABLE_UTILS=OFF \
    -DENABLE_LIBDCERPC=OFF -DENABLE_LIBKRB5=OFF -DENABLE_GSSAPI=OFF \
    -DENABLE_LIBQUIC=OFF -DENABLE_RDMA=OFF -DENABLE_OPENSSL=ON -DOPENSSL_USE_STATIC_LIBS=ON \
    "-DPS4KIT_SMB2_OPENSSL_ROOT=$openssl" "-DPS4KIT_SMB2_FD_ROOT=$runtime"
cmake --build "$out/build" --target smb2 --parallel "${JOBS:-3}"
cmake --install "$out/build"
test -s "$prefix/lib/libsmb2.a"
test -s "$prefix/include/smb2/libsmb2-share-enum.h"
grep -E '^#define LIBSMB2_SRVSVC_V2' "$prefix/include/smb2/libsmb2.h"
grep -Fx '#define HAVE_OPENSSL 1' "$out/build/config.h"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libsmb2.a" > "$out/defined.txt"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libsmb2.a" > "$out/undefined.txt"
for symbol in smb2_share_enum_async smb2_share_enum_sync smb2_get_libsmb2Version smb2_set_seal smb2_set_sign; do
    grep -E " T $symbol$" "$out/defined.txt"
done
grep -E ' U RAND_bytes$' "$out/undefined.txt"
if grep -E ' U (random|srandom|rand|srand)$' "$out/undefined.txt"; then
    echo "Source aléatoire faible refusée" >&2; exit 1
fi
pc="$prefix/lib/pkgconfig/libsmb2.pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
printf '%s\n' 'Requires.private: libcrypto = 3.5.10' >> "$pc"
if [ "$mode" != host ]; then
    printf '%s\n' 'Libs.private: -lSceNet' >> "$pc"
fi
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/libsmb2"
cp "$source/COPYING" "$source/LICENCE-LGPL-2.1.txt" "$prefix/share/licenses/"
cp "$toolchain/libsmb2-7.0.0-security.patch" "$prefix/share/"
cp "$runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
cp "$toolchain/libsmb2-config.cmake" "$prefix/lib/cmake/libsmb2/"
printf '%s\n' "$mode" > "$prefix/share/libsmb2-profile"
printf '%s  %s\n' "$(sha256sum "$openssl/share/openssl-artifacts.sha256" | cut -d' ' -f1)" openssl-artifacts.sha256 > "$prefix/share/libsmb2-openssl.sha256"
cat > "$prefix/share/libsmb2-source.sha256" <<'EOF'
# https://github.com/sahlberg/libsmb2/releases/tag/libsmb2-7.0.0
# tag annoté bfda90bfb7634b99bcbc978855e91a9a551edf82 (non signé)
# https://codeload.github.com/sahlberg/libsmb2/tar.gz/62a861a043fadb69ee375464efb17e94099f8f76
b5a55dd1597f1de81f927015cf4cb865fe58ea48d80a0a6006f74c94eb915e29  libsmb2-62a861a.tar.gz
EOF
cat > "$prefix/share/licenses/README-redistribution.txt" <<'EOF'
Bibliothèque libsmb2 : LGPL-2.1-or-later, modifications dans le patch joint
sous les mêmes conditions. Les sources correspondantes, modifications, notices
et les possibilités de reliaison en cas de distribution statique doivent être
préservées. libdcerpc (licence BSD-2 séparée) n'est pas construit/distribué.
L'archive elle-même n'est pas publiée dans Git.
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libsmb2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libsmb2-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$openssl/lib/pkgconfig:$zlib/lib/pkgconfig"
pkg-config --exact-version=7.0.0 libsmb2
pkg-config --static --cflags --libs libsmb2
printf 'Préfixe autonome libsmb2 : %s\n' "$prefix"
