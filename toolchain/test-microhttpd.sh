#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 5 ]; then
    echo "Usage: $0 MODE SDK PREFIX TLS_PREFIX CREATE_FSELF" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 tls=$4 fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/microhttpd-profile")" = "$mode"
test "$(cat "$tls/share/tls-profile")" = "$mode"
test "$(cat "$prefix/share/tls-manifest.sha256")" = "$(sha256sum "$tls/share/tls-artifacts.sha256" | cut -d' ' -f1)"
(cd "$tls" && sha256sum --quiet -c share/tls-artifacts.sha256)
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/microhttpd-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/microhttpd-artifacts.sha256)"
    sha256sum --quiet -c share/microhttpd-artifacts.sha256
)
test -s "$prefix/lib/libmicrohttpd.a"
test -s "$prefix/include/microhttpd.h"
test -s "$prefix/share/licenses/libmicrohttpd-COPYING"
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$tls/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=1.0.11 libmicrohttpd
pkg-config --exact-version=3.8.14 gnutls
read -r -a cflags <<< "$(pkg-config --static --cflags libmicrohttpd)"
read -r -a libs <<< "$(pkg-config --static --libs libmicrohttpd)"
out=$(mktemp -d)
pid=
cleanup() {
    if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$out"
}
trap cleanup EXIT
if [ "$mode" = host ]; then
    clang-${llvm_major} -std=c11 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-microhttpd.c" -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$out/probe"
    # Certificats synthétiques strictement temporaires, aucune CA système.
    for name in trusted foreign; do
        openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj "/CN=$name test CA" -addext 'basicConstraints=critical,CA:TRUE' -addext 'keyUsage=critical,keyCertSign,cRLSign' -keyout "$out/$name.key" -out "$out/$name.pem" >/dev/null 2>&1
    done
    openssl req -new -newkey rsa:2048 -nodes -subj '/CN=localhost' -keyout "$out/server.key" -out "$out/server.csr" >/dev/null 2>&1
    printf 'subjectAltName=DNS:localhost\nbasicConstraints=critical,CA:FALSE\nkeyUsage=digitalSignature,keyEncipherment\nextendedKeyUsage=serverAuth\n' > "$out/extensions"
    openssl x509 -req -in "$out/server.csr" -CA "$out/trusted.pem" -CAkey "$out/trusted.key" -CAcreateserial -days 1 -extfile "$out/extensions" -out "$out/server.pem" >/dev/null 2>&1
    printf 'not a certificate\n' > "$out/bad.pem"
    set +e
    "$out/probe" https "$out/server.key" "$out/bad.pem" </dev/null > "$out/bad-port" 2>"$out/bad.log"
    bad_rc=$?
    set -e
    test "$bad_rc" = 5
    test ! -s "$out/bad-port"
    echo "Certificat serveur invalide refusé au démarrage"
    start() {
        scheme=$1
        rm -f "$out/control" "$out/port"
        mkfifo "$out/control"
        exec {ctl}<>"$out/control"
        args=("$scheme")
        [ "$scheme" != https ] || args+=("$out/server.key" "$out/server.pem")
        "$out/probe" "${args[@]}" <"$out/control" >"$out/port" 2>"$out/server.log" &
        pid=$!
        for _ in {1..100}; do
            [ ! -s "$out/port" ] || break
            kill -0 "$pid" || { cat "$out/server.log"; return 1; }
            sleep 0.05
        done
        port=$(cat "$out/port")
        [[ "$port" =~ ^[0-9]+$ ]]
    }
    stop() {
        printf 'q\n' >&"$ctl"
        wait "$pid"
        pid=
        exec {ctl}>&-
    }
    request() {
        local expected=$1 body=$2 route=$3
        shift 3
        local caflags=()
        [ "$scheme" != https ] || caflags+=(--cacert "$out/trusted.pem")
        status=$(curl -q --silent --show-error --noproxy '*' --connect-timeout 2 --max-time 5 --resolve "localhost:$port:127.0.0.1" "${caflags[@]}" "$@" -D "$out/headers" -o "$out/body" -w '%{http_code}' "$scheme://localhost:$port$route")
        test "$status" = "$expected"
        test "$(cat "$out/body")" = "$body"
        printf '%s %s => %s\n' "$scheme" "$route" "$status"
    }
    # Un échec quelconque (timeout, erreur de protocole...) ne prouve pas le refus attendu.
    expect_curl_failure() {
        local expected=$1 log=$2 rc=0
        shift 2
        curl -q --silent --show-error --noproxy '*' --connect-timeout 2 --max-time 5 "$@" >"$log" 2>&1 || rc=$?
        if [ "$rc" -ne "$expected" ]; then
            printf 'Échec curl attendu %s, obtenu %s : %s\n' "$expected" "$rc" "$log" >&2
            cat "$log" >&2
            return 1
        fi
    }
    for scheme in http https; do
        start "$scheme"
        request 200 ok /public
        request 401 denied /basic
        request 200 ok /basic --basic -u probe-user:probe-password
        request 401 denied /basic --basic -u probe-user:wrong
        request 401 denied /digest
        grep -iE '^WWW-Authenticate:.*algorithm=SHA-256' "$out/headers"
        request 200 ok /digest --digest -u probe-user:probe-password
        request 401 denied /digest --digest -u probe-user:wrong
        request 404 'not found' /missing
        if [ "$scheme" = https ]; then
            request 200 ok /public
            expect_curl_failure 60 "$out/foreign.log" --cacert "$out/foreign.pem" --resolve "localhost:$port:127.0.0.1" "https://localhost:$port/public"
            request 200 ok /public
            expect_curl_failure 60 "$out/hostname.log" --cacert "$out/trusted.pem" --resolve "wrong.invalid:$port:127.0.0.1" "https://wrong.invalid:$port/public"
            request 200 ok /public
            echo "CA étrangère et mauvais nom refusés (curl 60)"
        fi
        stop
        caflags=()
        [ "$scheme" != https ] || caflags+=(--cacert "$out/trusted.pem")
        expect_curl_failure 7 "$out/stopped.log" --resolve "localhost:$port:127.0.0.1" "${caflags[@]}" "$scheme://localhost:$port/public"
        start "$scheme"
        request 200 ok /public
        stop
        echo "$scheme : arrêt et redémarrage vérifiés"
    done
else
    export PS4_KIT_MODE="$mode"
    for lang in c cpp; do
        driver="$sdk/bin/ps4-kit-cc"; std=c11; xlang=c
        if [ "$lang" = cpp ]; then driver="$sdk/bin/ps4-kit-c++"; std=c++20; xlang=c++; fi
        name="$out/probe-$mode-$lang"
        "$driver" -std="$std" -x "$xlang" "${cflags[@]}" -c "$toolchain/test-microhttpd.c" -o "$name.o"
        "$driver" "$name.o" -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$name"
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in MHD_start_daemon MHD_digest_auth_check3 gnutls_handshake ps4kit_p11_internal__p11_kit_init; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    done
fi
