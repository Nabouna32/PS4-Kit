#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 7 ] || { echo "Usage : $0 MODE SDK ARCHIVE OPENSSL ZLIB ZSTD OUTPUT" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") archive=$(realpath -e "$3") openssl=$(realpath -e "$4") zlib=$(realpath -e "$5") zstd=$(realpath -e "$6") out=$7
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
for path in "$sdk" "$archive" "$openssl" "$zlib" "$zstd" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256")))' "$toolchain/mariadb-connector-c.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
case "$mode" in
 host) ;;
 debug|release)
   sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
   python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha";;
 *) exit 2;;
esac
grep -Fx "$mode" "$openssl/share/openssl-profile"
(cd "$openssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
grep -Fx "$mode" "$zstd/share/zstd-profile"
(cd "$zstd"; sha256sum --quiet -c share/zstd-artifacts.sha256)
mkdir "$out"
if [[ $mode != host ]]; then
 printf '%s\n' "$sdk" > "$out/build-sdk.path"
 printf '%s\n' "$sdksha" > "$out/build-sdk.sha256"
fi
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
cmp "$out/zlib-identity" "$openssl/share/openssl-zlib.identity"
tar -xf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/mariadb-connector-c-$version-src"
printf '%s  %s\n' "$notice" "$src/COPYING.LIB" | sha256sum -c -
patch -d "$src" -p1 --fuzz=0 < "$toolchain/mariadb-3.4.12-static-fd.patch"
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export LC_ALL=C PKG_CONFIG_LIBDIR="$openssl/lib/pkgconfig:$zlib/lib/pkgconfig:$zstd/lib/pkgconfig"
pkg-config --exact-version=3.5.10 openssl
pkg-config --exact-version=1.6.0 libzstd
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
 -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX=/ps4-kit/mariadb -DINSTALL_LAYOUT=DEB \
 "-DCMAKE_C_FLAGS=-I$runtime" -DWITH_UNIT_TESTS=OFF -DWITH_TOOLS=OFF -DWITH_CURL=OFF \
 -DWITH_MYSQLCOMPAT=OFF -DWITH_EXTERNAL_ZLIB=ON -DWITH_DYNCOL=ON -DWITH_SSL=OPENSSL \
 -DDEFAULT_SSL_VERIFY_SERVER_CERT=ON -DENABLED_LOCAL_INFILE=OFF \
 "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_LIBRARY_DEBUG=$zlib/lib/libz.a" "-DZLIB_LIBRARY_RELEASE=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
 "-DZSTD_LIBRARIES=$zstd/lib/libzstd.a" "-DZSTD_INCLUDE_DIRS=$zstd/include" \
 -DOPENSSL_USE_STATIC_LIBS=ON "-DOPENSSL_SSL_LIBRARY=$openssl/lib/libssl.a" "-DOPENSSL_CRYPTO_LIBRARY=$openssl/lib/libcrypto.a" "-DOPENSSL_INCLUDE_DIR=$openssl/include" \
 -DPLUGIN_DIALOG=OFF -DPLUGIN_CLIENT_ED25519=STATIC -DPLUGIN_CACHING_SHA2_PASSWORD=STATIC -DPLUGIN_SHA256_PASSWORD=STATIC -DPLUGIN_PARSEC=STATIC \
 -DPLUGIN_AUTH_GSSAPI_CLIENT=OFF -DPLUGIN_MYSQL_OLD_PASSWORD=OFF -DPLUGIN_MYSQL_CLEAR_PASSWORD=OFF -DPLUGIN_ZSTD=STATIC \
 2>&1 | tee "$out/configure.log"
grep -E '^-- Static PLUGINS.*pvio_socket' "$out/configure.log"
grep -E '^-- Dynamic PLUGINS *$' "$out/configure.log"
cmake --build "$out/build" --target mariadbclient --parallel "${JOBS:-2}" 2>&1 | tee "$out/make.log"
