#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ] && [ "$#" != 5 ]; then
    echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF [HOST_ZLIB_PREFIX]" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/openssl-profile")" = "$mode"
if [ "$mode" = host ]; then
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$5")
else
    [ "$#" = 4 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/openssl-zlib.identity"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/openssl-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/openssl-artifacts.sha256)"
    sha256sum --quiet -c share/openssl-artifacts.sha256
)
test -s "$prefix/lib/libcrypto.a"
test -s "$prefix/lib/libssl.a"
test -s "$prefix/share/licenses/OpenSSL-LICENSE.txt"
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
for package in openssl libssl libcrypto; do
    pkg-config --exact-version=3.5.10 "$package"
    test "$(realpath "$(pkg-config --path "$package")")" = "$(realpath "$prefix/lib/pkgconfig/$package.pc")"
done
read -r -a cflags <<< "$(pkg-config --static --cflags openssl)"
read -r -a libs <<< "$(pkg-config --static --libs openssl)"
for i in "${!libs[@]}"; do
    if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi
done
runtime=$(cat "$prefix/share/openssl-runtime-prefix")
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE OPENSSL_CONF OPENSSL_CONF_INCLUDE OPENSSL_MODULES OPENSSL_ENGINES SSL_CERT_FILE SSL_CERT_DIR
    # Certificats synthétiques strictement temporaires, aucune CA système.
    for name in trusted foreign; do
        openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj "/CN=$name test CA" -addext 'basicConstraints=critical,CA:TRUE' -addext 'keyUsage=critical,keyCertSign,cRLSign' -keyout "$out/$name.key" -out "$out/$name.pem" >/dev/null 2>&1
    done
    openssl req -new -newkey rsa:2048 -nodes -subj '/CN=localhost' -keyout "$out/server.key" -out "$out/server.csr" >/dev/null 2>&1
    printf 'subjectAltName=DNS:localhost\nbasicConstraints=critical,CA:FALSE\nkeyUsage=digitalSignature,keyEncipherment\nextendedKeyUsage=serverAuth\n' > "$out/extensions"
    openssl x509 -req -in "$out/server.csr" -CA "$out/trusted.pem" -CAkey "$out/trusted.key" -CAcreateserial -days 1 -extfile "$out/extensions" -out "$out/server.pem" >/dev/null 2>&1
    printf 'not a certificate\n' > "$out/bad.pem"
else
    export PS4_KIT_MODE="$mode"
fi
for lang in c cpp; do
    if [ "$lang" = c ]; then
        xlang=c; std=c11; driver="$sdk/bin/ps4-kit-cc"
        [ "$mode" != host ] || driver=clang-${llvm_major}
    else
        xlang=c++; std=c++20; driver="$sdk/bin/ps4-kit-c++"
        [ "$mode" != host ] || driver=clang++-${llvm_major}
    fi
    name="$out/probe-$mode-$lang"
    "$driver" -std="$std" -x "$xlang" "${cflags[@]}" -c "$toolchain/test-openssl.c" -o "$name.o"
    "$driver" "$name.o" -Wl,-t -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$name" > "$out/$lang-link.log" 2>&1 || { cat "$out/$lang-link.log" >&2; exit 1; }
    for library in libssl.a libcrypto.a; do
        selected=$(grep -m1 -E "/$library(\\(|$)" "$out/$lang-link.log" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$prefix/lib/$library")"
    done
    selected=$(grep -m1 -E '/libz.a(\(|$)' "$out/$lang-link.log" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$zlib/lib/libz.a")"
    echo "$lang : archives OpenSSL et zlib exactes vérifiées"
    if [ "$mode" = host ]; then
        timeout 30 "$name" "$out/server.pem" "$out/server.key" "$out/trusted.pem" "$out/foreign.pem" "$out/bad.pem" "$runtime"
    else
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in SSL_connect SSL_accept EVP_Q_digest COMP_zlib OPENSSL_init_ssl deflate inflate; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        llvm-readelf-${llvm_major} -d "$name" | grep -E 'NEEDED.*libSceNet\.so'
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    fi
done
# Qualifier aussi la configuration CMake importée et relocalisable.
mkdir "$out/consumer"
cp "$toolchain/test-openssl.c" "$out/consumer/probe.c"
cat > "$out/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(openssl_consumer LANGUAGES C)
set(OPENSSL_USE_STATIC_LIBS TRUE)
find_package(OpenSSL 3.5.10 EXACT CONFIG REQUIRED PATHS "${OPENSSL_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_compile_features(probe PRIVATE c_std_11)
target_link_libraries(probe PRIVATE OpenSSL::SSL)
target_link_options(probe PRIVATE -Wl,-t)
EOF
args=()
if [ "$mode" != host ]; then
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
else
    args+=("-DCMAKE_C_COMPILER=clang-${llvm_major}" "-DZLIB_ROOT=$zlib")
fi
cmake -S "$out/consumer" -B "$out/build" -G Ninja "${args[@]}" "-DOPENSSL_PREFIX=$prefix"
cmake --build "$out/build" --verbose > "$out/cmake-link.log" 2>&1 || { cat "$out/cmake-link.log"; exit 1; }
for library in "$prefix/lib/libssl.a" "$prefix/lib/libcrypto.a" "$zlib/lib/libz.a"; do
    grep -Fx "$library" "$out/cmake-link.log" >/dev/null || grep -F "$library(" "$out/cmake-link.log" >/dev/null
done
if [ "$mode" = host ]; then
    timeout 30 "$out/build/probe" "$out/server.pem" "$out/server.key" "$out/trusted.pem" "$out/foreign.pem" "$out/bad.pem" "$runtime"
else
    OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$out/build/probe" -out="$out/probe-cmake.oelf" --eboot "$out/probe-cmake.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$out/probe-cmake.oelf" -P "$sdk/cmake/check-oelf.cmake"
    sha256sum "$out/probe-cmake.oelf"
fi
