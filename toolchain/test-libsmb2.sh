#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || [ "$#" = 7 ] || { echo "Usage : $0 MODE SDK PREFIX OPENSSL_PREFIX CREATE_FSELF [ARCHIVE_HOST ZLIB_HOST_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 openssl=$4 fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
if [ "$mode" = host ]; then
    [ "$#" = 7 ] || exit 2
    zlib=$(realpath -e "$7")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$openssl/share/openssl-zlib.identity"
grep -Fx "$mode" "$prefix/share/libsmb2-profile"
grep -Fx "$mode" "$openssl/share/openssl-profile"
for pair in "libsmb2:$prefix" "openssl:$openssl"; do
    name=${pair%%:*}; root=${pair#*:}
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
done
grep -Fx "$(sha256sum "$openssl/share/openssl-artifacts.sha256" | cut -d' ' -f1)  openssl-artifacts.sha256" "$prefix/share/libsmb2-openssl.sha256"
cmp "$toolchain/libsmb2-7.0.0-security.patch" "$prefix/share/libsmb2-7.0.0-security.patch"
cmp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
unset NTLM_USER_FILE PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$openssl/lib/pkgconfig:$zlib/lib/pkgconfig"
pkg-config --exact-version=7.0.0 libsmb2
test "$(realpath "$(pkg-config --path libsmb2)")" = "$(realpath "$prefix/lib/pkgconfig/libsmb2.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags libsmb2)"
read -r -a libs <<< "$(pkg-config --static --libs libsmb2)"
for i in "${!libs[@]}"; do
    if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    [ "$#" = 7 ] || { echo "Archive officielle et zlib explicite requises pour la qualification hôte" >&2; exit 2; }
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major} "-DZLIB_ROOT=$zlib")
    "$cc" -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libsmb2-entropy.c" \
      "${libs[@]}" -Wl,--wrap=RAND_bytes -o "$tmp/entropy"
    timeout 10 "$tmp/entropy"
    printf '%s  %s\n' b5a55dd1597f1de81f927015cf4cb865fe58ea48d80a0a6006f74c94eb915e29 "$6" | sha256sum -c -
    tar -xf "$6" -C "$tmp"
    source="$tmp/libsmb2-62a861a043fadb69ee375464efb17e94099f8f76"
    private=(-I "$prefix/include/smb2" -I "$source/include" -I "$source/lib")
    "$cc" -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror "${cflags[@]}" "${private[@]}" \
      "$toolchain/test-libsmb2-security.c" "${libs[@]}" \
      -Wl,--wrap=RAND_bytes,--wrap=smb2_pdu_add_signature -o "$tmp/security"
    timeout 10 "$tmp/security"
    "$cc" -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror "${cflags[@]}" "${private[@]}" \
      "$toolchain/test-libsmb2-loopback.c" "${libs[@]}" \
      -Wl,--wrap=bind,--wrap=connect,--wrap=smb2_pdu_add_signature,--wrap=smb3_encrypt_pdu,--wrap=smb3_decrypt_pdu \
      -o "$tmp/loopback"
    timeout 20 "$tmp/loopback"
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/libsmb2.a" "$openssl/lib/libcrypto.a" "$zlib/lib/libz.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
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
    "$driver" -std="$std" -D_GNU_SOURCE -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libsmb2.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libsmb2.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(smb2_consumer C)
find_package(libsmb2 7.0.0 EXACT CONFIG REQUIRED PATHS "${SMB2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE SMB2::SMB2)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DSMB2_PREFIX=$prefix" "-DSMB2_OPENSSL_PREFIX=$openssl"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "libsmb2 $mode : consommation générique ; tests réseau limités à la boucle locale hôte ; aucun test console"
