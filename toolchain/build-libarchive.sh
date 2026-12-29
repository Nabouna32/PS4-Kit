#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 10 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OUT ZLIB BZIP2 XZ ZSTD EXPAT OPENSSL [LZ4]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4 zlib=$5 bz=$6 xz=$7 zstd=$8 expat=$9; shift 9; ssl=$1; shift
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out" "$zlib" "$bz" "$xz" "$zstd" "$expat" "$ssl" "$@"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
source "$toolchain/libarchive-closure.sh"
archive_closure "$mode" "$zlib" "$bz" "$xz" "$zstd" "$expat" "$ssl" "$@"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/libarchive.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libarchive-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libarchive-3.8.12-no-external-filter.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libarchive-3.8.12-orbis-static.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libarchive-3.8.12-declared-flags.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libarchive-3.8.12-no-process-object.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libarchive-3.8.12-expat-header.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$archive_pc_path"
args=()
crypto_tail="$zlib/lib/libz.a;-pthread"
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args+=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DICONV_INCLUDE_DIR=/usr/include);;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DICONV_INCLUDE_DIR=$sdk/include"); crypto_tail="$zlib/lib/libz.a;-lSceNet";;
 *) exit 2;;
esac
lz4_args=(-DENABLE_LZ4=OFF)
if [ "$archive_feature" = lz4 ]; then
    lz4_args=(-DENABLE_LZ4=ON "-DLZ4_LIBRARY=$archive_lz4/lib/liblz4.a" "-DLZ4_INCLUDE_DIR=$archive_lz4/include")
fi
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
    "-DCMAKE_INSTALL_PREFIX=$out/prefix" -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF \
    -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF -DENABLE_TEST=OFF \
    -DENABLE_ACL=OFF -DENABLE_XATTR=OFF -DENABLE_ICONV=ON -DLIBICONV_PATH:FILEPATH= \
    -DENABLE_MBEDTLS=OFF -DENABLE_NETTLE=OFF -DENABLE_MD=OFF -DENABLE_LIBB2=OFF \
    "${lz4_args[@]}" -DENABLE_LZO=OFF -DENABLE_PCREPOSIX=OFF -DENABLE_PCRE2POSIX=OFF -DENABLE_LIBGCC=OFF \
    -DENABLE_CNG=OFF -DENABLE_LIBXML2=OFF -DENABLE_BSDXML=OFF -DENABLE_WIN32_XMLLITE=OFF \
    -DHAVE_WAITPID=0 -DHAVE_FORK=0 -DHAVE_VFORK=0 -DHAVE_POSIX_SPAWNP=0 \
    -DENABLE_ZLIB=ON "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
    -DENABLE_BZip2=ON "-DBZIP2_LIBRARY_RELEASE=$bz/lib/libbz2.a" "-DBZIP2_LIBRARY_DEBUG=$bz/lib/libbz2.a" "-DBZIP2_INCLUDE_DIR=$bz/include" \
    -DENABLE_LZMA=ON "-DLIBLZMA_LIBRARY=$xz/lib/liblzma.a" "-DLIBLZMA_INCLUDE_DIR=$xz/include" \
    -DENABLE_ZSTD=ON "-DZSTD_LIBRARY=$zstd/lib/libzstd.a" "-DZSTD_INCLUDE_DIR=$zstd/include" \
    -DENABLE_EXPAT=ON "-DEXPAT_LIBRARY=$expat/lib/libexpat.a" "-DEXPAT_INCLUDE_DIR=$expat/include" \
    -DENABLE_OPENSSL=ON -DOPENSSL_USE_STATIC_LIBS=TRUE "-DOPENSSL_INCLUDE_DIR=$ssl/include" \
    "-DOPENSSL_CRYPTO_LIBRARY=$ssl/lib/libcrypto.a" "-DOPENSSL_SSL_LIBRARY=$ssl/lib/libssl.a" \
    "-DARCHIVE_OPENSSL_STATIC_LIBS=$crypto_tail" -DCMAKE_REQUIRE_FIND_PACKAGE_ZLIB=ON \
    -DCMAKE_REQUIRE_FIND_PACKAGE_BZip2=ON -DCMAKE_REQUIRE_FIND_PACKAGE_LibLZMA=ON \
    -DCMAKE_REQUIRE_FIND_PACKAGE_EXPAT=ON -DCMAKE_REQUIRE_FIND_PACKAGE_OpenSSL=ON
config="$out/build/config.h"
for feature in HAVE_LIBZ HAVE_LIBBZ2 HAVE_LIBLZMA HAVE_LIBZSTD HAVE_LIBEXPAT HAVE_EXPAT_H HAVE_LIBCRYPTO HAVE_ICONV HAVE_PKCS5_PBKDF2_HMAC_SHA1 ARCHIVE_CRYPTO_MD5_OPENSSL ARCHIVE_CRYPTO_SHA1_OPENSSL ARCHIVE_CRYPTO_SHA256_OPENSSL ARCHIVE_CRYPTO_SHA384_OPENSSL ARCHIVE_CRYPTO_SHA512_OPENSSL ARCHIVE_CRYPTO_RMD160_OPENSSL; do
    grep -Fx "#define $feature 1" "$config"
done
if grep -E '^#define (HAVE_WAITPID|HAVE_FORK|HAVE_VFORK|HAVE_POSIX_SPAWNP|HAVE_LIBLZO2) ' "$config"; then exit 1; fi
if [ "$archive_feature" = lz4 ]; then
    for feature in HAVE_LIBLZ4 HAVE_LZ4_H HAVE_LZ4HC_H; do grep -Fx "#define $feature 1" "$config"; done
else
    if grep -E '^#define HAVE_LIBLZ4 ' "$config"; then exit 1; fi
fi
cmake --build "$out/build" --target archive_static --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libarchive.a"
