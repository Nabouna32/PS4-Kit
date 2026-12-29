#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 8 ]; then
    echo "Usage: $0 MODE SDK PREFIX CRYPTO_PREFIX ASN1_PREFIX UNISTRING_PREFIX IDN2_PREFIX CREATE_FSELF" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 crypto=$4 asn1=$5 text=$6 idn=$7 fself=$8
toolchain=$(cd "$(dirname "$0")" && pwd)
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$crypto/lib/pkgconfig:$asn1/lib/pkgconfig:$text/lib/pkgconfig:$idn/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=3.8.14 gnutls
read -r -a cflags <<< "$(pkg-config --static --cflags gnutls)"
read -r -a libs <<< "$(pkg-config --static --libs gnutls)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [ "$mode" = host ]; then
    anchor="$prefix/share/anchors/root.pem"
    module="$prefix/share/p11-kit/modules/ps4kit-trust.module"
    # Essai uniquement dans un paquet de qualification vide ; ne touche aucune ancre réelle.
    test ! -e "$anchor"
    test "$(cat "$module")" = "$(printf 'module: ps4kit:trust\ntrust-policy: yes\ncritical: yes\n')"
    trap 'rm -f "$anchor"; printf "module: ps4kit:trust\ntrust-policy: yes\ncritical: yes\n" > "$module"; rm -rf "$out"' EXIT
    for name in trusted foreign; do
        openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj "/CN=$name test root" -addext 'basicConstraints=critical,CA:TRUE' -addext 'keyUsage=critical,keyCertSign,cRLSign' -keyout "$out/$name-root.key" -out "$out/$name-root.pem" >/dev/null 2>&1
        openssl req -new -newkey rsa:2048 -nodes -subj '/CN=localhost' -keyout "$out/$name-leaf.key" -out "$out/$name-leaf.csr" >/dev/null 2>&1
        printf 'subjectAltName=DNS:localhost\nbasicConstraints=critical,CA:FALSE\nkeyUsage=digitalSignature,keyEncipherment\nextendedKeyUsage=serverAuth\n' > "$out/extensions"
        openssl x509 -req -in "$out/$name-leaf.csr" -CA "$out/$name-root.pem" -CAkey "$out/$name-root.key" -CAcreateserial -days 1 -extfile "$out/extensions" -out "$out/$name-leaf.pem" >/dev/null 2>&1
    done
    cp "$out/trusted-root.pem" "$anchor"
    clang-${llvm_major} -std=c11 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-gnutls-static.c" -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$out/probe"
    args=("$out/trusted-leaf.pem" "$out/trusted-leaf.key" "$out/foreign-leaf.pem" "$out/foreign-leaf.key")
    env -i HOME="$out" PATH=/usr/bin:/bin LC_ALL=C "$out/probe" "${args[@]}"
    printf 'module: ps4kit:trust\ntrust-policy: no\ncritical: yes\n' > "$module"
    env -i HOME="$out" PATH=/usr/bin:/bin LC_ALL=C "$out/probe" "${args[@]}" --no-trust
elif [[ "$mode" = debug || "$mode" = release ]]; then
    export PS4_KIT_MODE="$mode"
    for lang in c cpp; do
        driver="$sdk/bin/ps4-kit-cc"; std=c11; xlang=c
        if [ "$lang" = cpp ]; then driver="$sdk/bin/ps4-kit-c++"; std=c++20; xlang=c++; fi
        name="$out/probe-$mode-$lang"
        "$driver" -std="$std" -x "$xlang" "${cflags[@]}" -c "$toolchain/test-gnutls-static.c" -o "$name.o"
        "$driver" "$name.o" -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$name"
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in gnutls_certificate_set_x509_system_trust p11_kit_modules_load ps4kit_p11_internal_ps4kit_trust_get_function_list ps4kit_p11_internal__p11_kit_init; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    done
else
    echo "Mode inconnu" >&2; exit 2
fi
