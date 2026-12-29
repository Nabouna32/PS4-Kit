#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 6 ] || { echo "Usage : $0 MODE SDK ARCHIVE OPENSSL ZLIB OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") openssl=$(realpath -e "$4") zlib=$(realpath -e "$5") out=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
for path in "$sdk" "$archive" "$openssl" "$zlib" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/libssh.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
grep -Fx "$mode" "$openssl/share/openssl-profile"
(cd "$openssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
mkdir "$out"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" >"$out/zlib-identity"
cmp "$out/zlib-identity" "$openssl/share/openssl-zlib.identity"
tar -xf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libssh-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" <"$toolchain/libssh-0.12.2-explicit-client.patch"
patch -p1 --fuzz=0 -d "$src" <"$toolchain/libssh-0.12.2-fd-contract.patch"
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
export LC_ALL=C
export PKG_CONFIG_LIBDIR="$openssl/lib/pkgconfig:$zlib/lib/pkgconfig"
pkg-config --exact-version=3.5.10 openssl
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args+=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug) export PS4_KIT_MODE=debug; type=Debug; args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" -DLIBSSH_ORBIS=ON);;
 release) export PS4_KIT_MODE=release; type=Release; args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" -DLIBSSH_ORBIS=ON);;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
  -DCMAKE_INSTALL_PREFIX="$out/prefix" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  "-DPS4_KIT_RUNTIME_INCLUDE=$runtime" -DCMAKE_FIND_PACKAGE_PREFER_CONFIG=ON "-DLIBSSH_OPENSSL_ROOT=$openssl/lib/cmake/OpenSSL" \
  -DOPENSSL_USE_STATIC_LIBS=ON "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_LIBRARY_RELEASE=$zlib/lib/libz.a" \
  "-DZLIB_LIBRARY_DEBUG=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
  -DBUILD_SHARED_LIBS=OFF -DWITH_GSSAPI=OFF -DWITH_ZLIB=ON -DWITH_SFTP=ON -DWITH_SERVER=OFF \
  -DWITH_GCRYPT=OFF -DWITH_MBEDTLS=OFF -DWITH_PCAP=OFF -DWITH_EXAMPLES=OFF -DWITH_NACL=OFF \
  -DWITH_FIDO2=OFF -DWITH_EXEC=OFF -DWITH_INSECURE_NONE=OFF -DWITH_SYMBOL_VERSIONING=OFF \
  -DWITH_PKCS11_URI=OFF -DWITH_PKCS11_PROVIDER=OFF -DWITH_DEBUG_CALLTRACE=OFF
cmake --build "$out/build" --target ssh --parallel 2
cmake --install "$out/build"
test -s "$out/prefix/lib/libssh.a"
