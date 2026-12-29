#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 10 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OPENSSL ZSTD BROTLI NGHTTP2 IDNA OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 openssl=$4 zstd=$5 brotli=$6 nghttp2=$7 idna=$8 out=$9
version=${PS4_KIT_CURL_VERSION:-8.24.0}
case "$version" in
  8.24.0) source_sha=879678355aba249bff88332d297dae28c606dbd435720faa52d166c2abf15ef4; archive_name=curl-8.24.0.tar.gz ;;
  8.22.0) source_sha=f7ef3ae8a22e521f289803fe93543eb64c329b58aa73a9e224dfd915a2a5f4f7; archive_name=curl-8.22.0.tar.xz ;;
  *) echo "Version cURL non verrouillée" >&2; exit 2 ;;
esac

case "$mode" in host|debug|release) ;; *) exit 2;; esac
if [ "$mode" = host ]; then
    [ "$#" = 10 ] || exit 2
    zlib=$(realpath -e "${10}")
else
    [ "$#" = 9 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
for path in "$zlib" "$sdk" "$archive" "$openssl" "$zstd" "$brotli" "$nghttp2" "$idna" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
printf '%s  %s\n' "$source_sha" "$archive" | sha256sum -c -
for pair in "openssl:$openssl" "zstd:$zstd" "brotli:$brotli" "nghttp2:$nghttp2" "tls:$idna"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
done
mkdir -p "$out"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
cmp "$out/zlib-identity" "$openssl/share/openssl-zlib.identity"
zlibpc="$zlib/lib/pkgconfig"; zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"
zlibversion=$(sed -n 's/^version //p' "$out/zlib-identity")
tar -xf "$archive" -C "$out"
source="$out/curl-$version"
prefix="$out/prefix"
printf '%s  %s\n' 82f2f4427d6545ee5aaac4f0b80428da6cc8ba41c2cf5da3a03680ec327b9681 "$source/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/curl-$version-fd.patch"
security_patches=()
if [[ "$version" == 8.22.0 ]]; then
    while IFS= read -r cve; do
        [[ "$cve" =~ ^CVE-[0-9]{4}-[0-9]+$ ]]
        security_patches+=("$toolchain/curl-$version-$cve.patch")
    done < "$toolchain/curl-$version-security.series"
    for fix in "${security_patches[@]}"; do patch --fuzz=0 -p1 -d "$source" < "$fix"; done
    patch --fuzz=0 -p1 -d "$source" < "$toolchain/curl-8.22.0-wakeup-pipe.patch"
fi
args=()
profile_flags=()
extra_cflags=""
if [[ "$version" == 8.22.0 ]]; then
    profile_flags+=(-DCURL_ENABLE_SMB=ON -DCURL_ENABLE_NTLM=ON)
fi
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
    args+=("-DZLIB_ROOT=$zlib")
else
    export PS4_KIT_MODE="$mode"
    args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" -DHAVE_ACCEPT4=OFF -DHAVE_PIPE2=OFF -DHAVE_STROPTS_H=OFF -DCMAKE_DEBUG_POSTFIX=)
    build_type="${mode^}"
    if [[ "$version" == 8.22.0 ]]; then
        extra_cflags=" -DPS4_KIT_CURL_INET_FD_COMPAT=1"
    fi
fi
test -s "$zliblib"
export PKG_CONFIG_LIBDIR="$openssl/lib/pkgconfig:$zstd/lib/pkgconfig:$brotli/lib/pkgconfig:$nghttp2/lib/pkgconfig:$idna/lib/pkgconfig:$zlibpc"
for entry in "openssl:3.5.10" "libzstd:1.6.0" "libbrotlidec:1.2.1" "libbrotlicommon:1.2.1" \
             "libnghttp2:1.72.0" "libidn2:2.3.8" "libunistring:1.5" "zlib:$zlibversion"; do
    pkg-config --exact-version="${entry#*:}" "${entry%%:*}"
done
# Profil explicite : pas de backend TLS concurrent, de lib système implicite,
# ni de protocole retiré de la version amont.
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" "${profile_flags[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DCMAKE_C_FLAGS="-I$runtime$extra_cflags" -DCMAKE_FIND_PACKAGE_PREFER_CONFIG=ON \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON -DBUILD_CURL_EXE=OFF \
    -DBUILD_LIBCURL_DOCS=OFF -DBUILD_MISC_DOCS=OFF -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF \
    -DCURL_USE_PKGCONFIG=OFF -DCURL_USE_CMAKECONFIG=ON \
    -DCURL_USE_OPENSSL=ON -DOPENSSL_USE_STATIC_LIBS=ON "-DOpenSSL_DIR=$openssl/lib/cmake/OpenSSL" \
    -DCURL_ZLIB=ON "-DZLIB_LIBRARY=$zliblib" "-DZLIB_LIBRARY_RELEASE=$zliblib" "-DZLIB_LIBRARY_DEBUG=$zliblib" "-DZLIB_INCLUDE_DIR=$zlibinc" \
    -DCURL_BROTLI=ON -DBROTLI_USE_STATIC_LIBS=ON \
    "-DBROTLI_INCLUDE_DIR=$brotli/include" "-DBROTLICOMMON_LIBRARY=$brotli/lib/libbrotlicommon.a" \
    "-DBROTLIDEC_LIBRARY=$brotli/lib/libbrotlidec.a" -DCURL_ZSTD=ON -DZSTD_USE_STATIC_LIBS=ON \
    "-DZSTD_INCLUDE_DIR=$zstd/include" "-DZSTD_LIBRARY=$zstd/lib/libzstd.a" \
    -DUSE_NGHTTP2=ON -DNGHTTP2_USE_STATIC_LIBS=ON \
    "-DNGHTTP2_INCLUDE_DIR=$nghttp2/include" "-DNGHTTP2_LIBRARY=$nghttp2/lib/libnghttp2.a" \
    -DUSE_LIBIDN2=ON "-DLIBIDN2_INCLUDE_DIR=$idna/include" \
    "-DLIBIDN2_LIBRARY=$idna/lib/libidn2.a;$idna/lib/libunistring.a" \
    -DCURL_USE_LIBPSL=OFF -DCURL_USE_LIBSSH2=OFF -DCURL_USE_LIBSSH=OFF -DCURL_USE_GSSAPI=OFF \
    -DCURL_DISABLE_LDAP=ON -DCURL_DISABLE_LDAPS=ON -DENABLE_ARES=OFF -DENABLE_IPV6=ON \
    -DCURL_CA_FALLBACK=OFF -DCURL_CA_BUNDLE=none -DCURL_CA_PATH=none \
    -DCURL_DISABLE_OPENSSL_AUTO_LOAD_CONFIG=ON -DHAVE_EVENTFD=OFF \
    -DUSE_NGTCP2=OFF -DUSE_QUICHE=OFF
cmake --build "$out/build" --target libcurl_static --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libcurl.a"
test -s "$prefix/include/curl/curl.h"
for feature in USE_OPENSSL USE_NGHTTP2 HAVE_BROTLI HAVE_ZSTD HAVE_LIBIDN2 USE_IPV6 HAVE_PIPE; do
    grep -Fx "#define $feature 1" "$out/build/lib/curl_config.h"
done
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses"
cp "$source/COPYING" "$prefix/share/licenses/curl-COPYING"
cp "$toolchain/curl-$version-fd.patch" "$prefix/share/"
for fix in "${security_patches[@]}"; do cp "$fix" "$prefix/share/"; done
if [[ "$version" == 8.22.0 ]]; then
    cp "$runtime/ps4-kit/socket.h" "$prefix/share/ps4-kit-socket.h"
    cp "$toolchain/curl-$version-security.series" "$prefix/share/"
    cp "$toolchain/curl-8.22.0-wakeup-pipe.patch" "$prefix/share/"
fi
cp "$runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
printf '%s\n' "$mode" > "$prefix/share/curl-profile"
for pair in "openssl:$openssl" "zstd:$zstd" "brotli:$brotli" "nghttp2:$nghttp2" "tls:$idna"; do
    name=${pair%%:*}; root=${pair#*:}
    printf '%s  %s\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name-artifacts.sha256"
done > "$prefix/share/curl-dependencies.sha256"
cp "$out/zlib-identity" "$prefix/share/curl-zlib.identity"
{
    printf '# https://curl.se/download/%s\n' "$archive_name"
    printf '# Signature détachée : 27EDEAF22F3ABCEB50DB9A125CC908FDB71E12C2\n'
    printf '%s  %s\n' "$source_sha" "$archive_name"
} > "$prefix/share/curl-source.sha256"
# La métadonnée amont contient des chemins de build et des libs transitives.
# Remplacer par les fournisseurs exacts et garder la liste de capacités réelle.
pc="$prefix/lib/pkgconfig/libcurl.pc"
for feature in HTTP HTTPS FTP FTPS; do
    grep '^supported_protocols=' "$pc" | grep -qw "$feature"
done
for feature in HTTP2 brotli zstd IDN IPv6 libz SSL; do
    grep '^supported_features=' "$pc" | grep -qw "$feature"
done
if [[ "$version" == 8.22.0 ]]; then
    for protocol in SMB SMBS; do grep '^supported_protocols=' "$pc" | grep -qw "$protocol"; done
    grep '^supported_features=' "$pc" | grep -qw NTLM
else
    if grep '^supported_protocols=' "$pc" | grep -Eqw 'SMB|SMBS'; then
        echo "Contrat amont incohérent : SMB retiré" >&2; exit 1
    fi
fi
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' \
    -e '/^Requires:/d' -e '/^Requires.private:/d' -e '/^Libs:/d' -e '/^Libs.private:/d' "$pc"
printf '%s\n' 'Libs: -L${libdir} -lcurl' \
    "Requires.private: openssl = 3.5.10, zlib = $zlibversion, libbrotlidec = 1.2.1, libbrotlicommon = 1.2.1, libzstd = 1.6.0, libnghttp2 = 1.72.0, libidn2 = 2.3.8, libunistring = 1.5" >> "$pc"
if [ "$mode" = host ]; then printf '%s\n' 'Libs.private: -pthread -lm -ldl' >> "$pc"
else printf '%s\n' 'Libs.private: -pthread -lm -lSceNet' >> "$pc"; fi
cp "$toolchain/CURLConfig.cmake" "$prefix/lib/cmake/CURL/"
python3 "$toolchain/relocate-curl-config.py" "$prefix/bin/curl-config"
rm -f -- "$prefix/lib/cmake/CURL"/CURLTargets*.cmake "$prefix/lib/cmake/CURL"/Find*.cmake
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/curl-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/curl-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$PKG_CONFIG_LIBDIR"
pkg-config --exact-version="$version" libcurl
pkg-config --static --cflags --libs libcurl
printf 'Préfixe autonome curl : %s\n' "$prefix"
