#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || [ "$#" = 6 ]; } || { echo "Usage : $0 MODE SDK PREFIX OPENSSL CREATE_FSELF [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 ssl=$4 fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/rtmp-profile"
(cd "$prefix"; sha256sum --quiet -c share/rtmp-artifacts.sha256)
grep -Fx "$mode" "$ssl/share/openssl-profile"
(cd "$ssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
grep -Fx "$(sha256sum "$ssl/share/openssl-artifacts.sha256" | cut -d' ' -f1)  openssl-artifacts.sha256" "$prefix/share/rtmp-openssl.sha256"
cmp "$toolchain/librtmp-2.6-client-profile.patch" "$prefix/share/librtmp-2.6-client-profile.patch"
cmp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    [ "$#" = 6 ] || exit 2
    zlib=$(realpath -e "$6")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"; zlibpc="$zlib/lib/pkgconfig"
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/rtmp-zlib.identity"
cmp "$prefix/share/rtmp-zlib.identity" "$ssl/share/openssl-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ssl/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=2.6 librtmp
pkg-config --exact-version=3.5.10 openssl
for pair in "librtmp:$prefix/lib/pkgconfig" "openssl:$ssl/lib/pkgconfig" "zlib:$zlibpc"; do
    name=${pair%%:*}; pcdir=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$pcdir/$name.pc")"
done
read -r -a cflags <<< "$(pkg-config --static --cflags librtmp)"
read -r -a libs <<< "$(pkg-config --static --libs librtmp)"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zliblib"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/librtmp.a" "$ssl/lib/libssl.a" "$ssl/lib/libcrypto.a" "$zliblib"; do
        selected=$(grep -m1 -E "/$(basename "$archive")(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$archive")"
    done
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 10 "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-librtmp.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-librtmp.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(rtmp_consumer C)
find_package(librtmp 2.6 EXACT CONFIG REQUIRED PATHS "${LIBRTMP_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE LibRTMP::LibRTMP)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBRTMP_PREFIX=$prefix" \
    "-DLIBRTMP_OPENSSL_ROOT=$ssl" "-DLIBRTMP_ZLIB_LIBRARY=$zliblib" "-DLIBRTMP_ZLIB_HEADER_DIR=$zlibinc"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
if [ "$mode" = host ]; then
    umask 077
    openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj '/CN=127.0.0.1' \
        -addext 'subjectAltName=IP:127.0.0.1' -keyout "$tmp/key.pem" -out "$tmp/cert.pem" > "$tmp/keygen.log" 2>&1
    "$cc" -std=c11 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-librtmp-host.c" \
        -Wl,--wrap=bind,--wrap=connect,-t "${libs[@]}" -o "$tmp/fixture" > "$tmp/fixture.trace" 2>&1 \
        || { cat "$tmp/fixture.trace" >&2; exit 1; }
    check_trace "$tmp/fixture.trace"
    timeout 10 "$tmp/fixture" plain "$tmp/cert.pem" "$tmp/key.pem"
    timeout 10 "$tmp/fixture" tls "$tmp/cert.pem" "$tmp/key.pem"
fi
echo "librtmp $mode : consommation ordinaire ; aucun test console"
