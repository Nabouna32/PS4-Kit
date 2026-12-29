#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 10 ]; } || { echo "Usage : $0 MODE SDK PREFIX OPENSSL ZSTD BROTLI NGHTTP2 IDNA CREATE_FSELF [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 openssl=$4 zstd=$5 brotli=$6 nghttp2=$7 idna=$8 fself=$9
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/curl-profile"
(cd "$prefix"; sha256sum --quiet -c share/curl-artifacts.sha256)
version=$("$prefix/bin/curl-config" --version)
version=${version#libcurl }
case "$version" in 8.22.0|8.24.0) ;; *) exit 2 ;; esac
cmp "$toolchain/curl-$version-fd.patch" "$prefix/share/curl-$version-fd.patch"
if [[ "$version" == 8.22.0 ]]; then
    cmp "$toolchain/../runtime/ps4-kit/socket.h" "$prefix/share/ps4-kit-socket.h"
    cmp "$toolchain/curl-$version-security.series" "$prefix/share/curl-$version-security.series"
    cmp "$toolchain/curl-8.22.0-wakeup-pipe.patch" "$prefix/share/"curl-8.22.0-wakeup-pipe.patch
    while IFS= read -r cve; do
        [[ "$cve" =~ ^CVE-[0-9]{4}-[0-9]+$ ]]
        cmp "$toolchain/curl-$version-$cve.patch" "$prefix/share/curl-$version-$cve.patch"
    done < "$toolchain/curl-$version-security.series"
fi
cmp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
for pair in "openssl:$openssl" "zstd:$zstd" "brotli:$brotli" "nghttp2:$nghttp2" "tls:$idna"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$prefix/share/curl-dependencies.sha256"
done
if [ "$mode" = host ]; then
    [ "$#" = 10 ] || exit 2
    zlib=$(realpath -e "${10}")
else
    [ "$#" = 9 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
zlibpc="$zlib/lib/pkgconfig"; zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/curl-zlib.identity"
cmp "$prefix/share/curl-zlib.identity" "$openssl/share/openssl-zlib.identity"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$openssl/lib/pkgconfig:$zstd/lib/pkgconfig:$brotli/lib/pkgconfig:$nghttp2/lib/pkgconfig:$idna/lib/pkgconfig:$zlibpc"
pkg-config --exact-version="$version" libcurl
test "$(realpath "$(pkg-config --path libcurl)")" = "$(realpath "$prefix/lib/pkgconfig/libcurl.pc")"
test "$("$prefix/bin/curl-config" --prefix)" = "$(realpath "$prefix")"
test "$("$prefix/bin/curl-config" --version)" = "libcurl $version"
"$prefix/bin/curl-config" --features | grep -Fx HTTP2
"$prefix/bin/curl-config" --protocols | grep -Fx HTTPS
"$prefix/bin/curl-config" --static-libs | grep -F "$prefix/lib/libcurl.a" | grep -F "$zliblib"
read -r -a cflags <<< "$(pkg-config --static --cflags libcurl)"
read -r -a libs <<< "$(pkg-config --static --libs libcurl)"
# Le pkg-config hôte expose -lz même en --static ; sélectionner l'archive
# réellement verrouillée au lieu d'autoriser la .so de la distribution.
for i in "${!libs[@]}"; do
    if [ "${libs[i]}" = -lz ]; then libs[i]="$zliblib"; fi
done
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/libcurl.a" "$openssl/lib/libssl.a" "$openssl/lib/libcrypto.a" \
                   "$zliblib" "$zstd/lib/libzstd.a" "$brotli/lib/libbrotlidec.a" "$brotli/lib/libbrotlicommon.a" \
                   "$nghttp2/lib/libnghttp2.a" "$idna/lib/libidn2.a" "$idna/lib/libunistring.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$archive")"
    done
    if grep -Eq '/lib(z|curl|ssl|crypto|brotlidec|brotlicommon|zstd|nghttp2|idn2|unistring)\.so' "$trace"; then
        echo "Fournisseur dynamique inattendu" >&2; return 1
    fi
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then timeout 10 "$binary"; else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libcurl.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libcurl.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(curl_consumer C)
find_package(CURL ${CURL_EXPECTED_VERSION} EXACT CONFIG REQUIRED PATHS "${CURL_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE CURL::libcurl_static)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DCURL_PREFIX=$prefix" "-DCURL_EXPECTED_VERSION=$version" \
    "-DCURL_OPENSSL_PREFIX=$openssl" "-DCURL_ZSTD_PREFIX=$zstd" "-DCURL_BROTLI_PREFIX=$brotli" \
    "-DCURL_NGHTTP2_PREFIX=$nghttp2" "-DCURL_IDNA_PREFIX=$idna" \
    "-DCURL_ZLIB_LIBRARY=$zliblib" "-DCURL_ZLIB_INCLUDE=$zlibinc"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
if [ "$mode" = host ]; then
    # Certificat local éphémère, clé jamais publiée ; tests strictement
    # confinés par wrappers bind/connect à un port boucle locale éphémère.
    umask 077
    openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj '/CN=127.0.0.1' \
        -addext 'subjectAltName=IP:127.0.0.1' -keyout "$tmp/key.pem" -out "$tmp/cert.pem" > "$tmp/keygen.log" 2>&1
    read -r -a net_flags <<< "$(pkg-config --static --cflags --libs libcurl libbrotlienc)"
    for i in "${!net_flags[@]}"; do if [ "${net_flags[i]}" = -lz ]; then net_flags[i]="$zliblib"; fi; done
    for fixture in http h2; do
        "$cc" -std=c11 -Wall -Wextra -Werror "$toolchain/test-libcurl-$fixture.c" \
            -Wl,--wrap=bind,--wrap=connect,-t "${net_flags[@]}" -o "$tmp/$fixture" > "$tmp/$fixture.trace" 2>&1 \
            || { cat "$tmp/$fixture.trace" >&2; exit 1; }
        check_trace "$tmp/$fixture.trace"
        selected=$(grep -m1 -E '/libbrotlienc.a(\(|$)' "$tmp/$fixture.trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$brotli/lib/libbrotlienc.a")"
    done
    timeout 10 "$tmp/http"
    timeout 10 "$tmp/h2" h2c "$tmp/cert.pem" "$tmp/key.pem"
    timeout 10 "$tmp/h2" tls "$tmp/cert.pem" "$tmp/key.pem"
    if [[ "$version" == 8.22.0 ]]; then
        pin=$(openssl x509 -in "$tmp/cert.pem" -pubkey -noout | openssl pkey -pubin -outform DER |
            openssl dgst -sha256 -binary | openssl base64 -A)
        [[ -n "$pin" ]]
        timeout 10 "$tmp/h2" tls-provider "$tmp/cert.pem" "$tmp/key.pem" "sha256//$pin"
    fi
fi
echo "libcurl $mode : consommation ordinaire ; aucun test console"
