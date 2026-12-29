#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Finaliser un staging OpenSSL déjà compilé et installé, sans reconstruire.
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK OUTPUT RUNTIME_PREFIX ZLIB_PREFIX" >&2; exit 2; }
mode=$1 sdk=$2 out=$3 runtime=$4 zlib=$5
case "$mode" in host|debug|release) ;; *) exit 2;; esac
toolchain=$(cd "$(dirname "$0")" && pwd)
source="$out/openssl-3.5.10"
prefix="$out/prefix"
test ! -e "$prefix"
python3 -B -c 'import posixpath,sys; p=sys.argv[1]; sys.exit(0 if p.startswith("/") and not p.startswith("//") and p!="/" and posixpath.normpath(p)==p else 2)' "$runtime"
export LC_ALL=C
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
for lib in libcrypto.a libssl.a; do
    cmp "$out/build/$lib" "$out/stage$runtime/lib/$lib"
done
test -d "$out/stage$runtime"
mv "$out/stage$runtime" "$prefix"
test -s "$prefix/lib/libcrypto.a"
test -s "$prefix/lib/libssl.a"
test -s "$prefix/include/openssl/ssl.h"
for name in openssl libssl libcrypto; do
    pc="$prefix/lib/pkgconfig/$name.pc"
    grep -Fx "prefix=$runtime" "$pc"
    sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
done
# Les métadonnées déclarent le fournisseur zlib exact, pas le chemin de build.
if [ "$mode" != host ]; then
    llvm-readelf-${llvm_major} --dyn-syms "$sdk/lib/libSceNet.so" | grep -E '[[:space:]]sceNetGetDnsInfo$'
fi
python3 -B "$toolchain/relocate-openssl-zlib.py" "$prefix" "$zlib" "$mode" "$out/zlib-identity"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-strings-${llvm_major} "$prefix/lib/libcrypto.a" > "$out/crypto-strings"
for name in engines-3 ossl-modules; do
    grep -Fx "$runtime/lib/$name" "$out/crypto-strings"
    if grep -F "$out/" "$out/crypto-strings" | grep -E "/$name$"; then
        echo "Chemin runtime lié au build : $name" >&2; exit 1
    fi
done
mkdir -p "$prefix/share/licenses"
printf '%s  %s\n' 7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a "$source/LICENSE.txt" | sha256sum -c -
cp "$source/LICENSE.txt" "$prefix/share/licenses/OpenSSL-LICENSE.txt"
printf '%s\n' "$mode" > "$prefix/share/openssl-profile"
printf '%s\n' "$runtime" > "$prefix/share/openssl-runtime-prefix"
cp "$out/zlib-identity" "$prefix/share/openssl-zlib.identity"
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
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig"
pkg-config --exact-version=3.5.10 openssl
pkg-config --static --cflags --libs openssl
printf 'Préfixe autonome OpenSSL : %s\n' "$prefix"
