#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Qualification uniquement : aucune installation du module et aucun test console.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if (( $# != 4 )); then
    echo "Usage : $0 SDK ARCHIVE_P11_KIT PREFIXE_TASN1_HOTE PREFIXE_TASN1_ORBIS" >&2
    exit 2
fi
cd "$(dirname "$0")/.."
sdk=$(realpath -e "$1")
archive=$(realpath -e "$2")
host=$(realpath -e "$3")
target=$(realpath -e "$4")
probe=$PWD/toolchain/test-p11kit-static.c
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

printf '%s  %s\n' 5fda95dc89964af32dbd8e01b139c166717cf96c4fee3d601bcd60bdb23d23c6 "$archive" | sha256sum -c
tar -xf "$archive" -C "$tmp"
src="$tmp/p11-kit-0.26.6"
printf '%s  %s\n' 2e1ba993904df807a10c3eda1e5c272338edc35674b679773a8b3ad460731054 "$src/COPYING" | sha256sum -c
patch -d "$src" -p1 --fuzz=0 < toolchain/p11-kit-0.26.6-static.patch

for prefix in "$host" "$target"; do
    test -f "$prefix/lib/pkgconfig/libtasn1.pc"
    test -f "$prefix/lib/libtasn1.a"
    test "$(PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" pkg-config --modversion libtasn1)" = 4.21.0
done
# Le générateur ASN.1 et create-fself sont des outils hôtes déjà disponibles.
command -v asn1Parser
command -v create-fself

targets=(p11-kit/libps4kit-p11.a trust/libps4kit-trust.a
    p11-kit/libp11-kit-internal.a common/libp11-common.a common/libp11-library.a
    common/libp11-asn1.a trust/liblibtrust-data.a)
options=(-Dlibdir=lib -Ddefault_library=static -Dlibffi=disabled -Dtrust_module=enabled
    -Dps4kit_static_trust=true -Dsystemd=disabled -Dbash_completion=disabled -Dtest=false
    --wrap-mode=nodownload)

link_probe() {
    local build=$1 driver=$2 prefix=$3 object=$4 output=$5
    shift 5
    (
        cd "$build"
        "$driver" "$object" -Wl,--start-group -Wl,--whole-archive p11-kit/libps4kit-p11.a \
            -Wl,--no-whole-archive trust/libps4kit-trust.a p11-kit/libp11-kit-internal.a \
            common/libp11-common.a common/libp11-library.a common/libp11-asn1.a \
            trust/liblibtrust-data.a "$prefix/lib/libtasn1.a" -Wl,--end-group "$@" -o "$output"
    )
}

unset PS4_KIT_MODE
fixture="$tmp/host-install"
mkdir -p "$fixture/share/p11-kit/modules" "$fixture/etc/pkcs11/modules" \
    "$fixture/share/anchors" "$fixture/empty-user"
config="$fixture/share/p11-kit/modules/ps4kit-trust.module"
printf 'user-config: none\n' > "$fixture/etc/pkcs11/pkcs11.conf"
printf 'module: ps4kit:trust\ntrust-policy: yes\ncritical: yes\n' > "$config"
for name in anchor foreign; do
    openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj "/CN=PS4Kit-Synthetic-$name" \
        -addext "basicConstraints=critical,CA:TRUE" -keyout "$tmp/$name.key" \
        -out "$tmp/$name.pem" >/dev/null 2>&1
    openssl x509 -in "$tmp/$name.pem" -outform DER -out "$tmp/$name.der"
done
cp "$tmp/anchor.pem" "$fixture/share/anchors/anchor.pem"

PKG_CONFIG_PATH="$host/lib/pkgconfig" CC=clang-${llvm_major} meson setup "$tmp/host" "$src" \
    --prefix "$fixture" "${options[@]}" -Duser_config="$fixture/empty-user" \
    -Dtrust_paths="$fixture/share/anchors/anchor.pem" --buildtype=debug
ninja -C "$tmp/host" -j2 "${targets[@]}"
clang-${llvm_major} -std=c11 -Wall -Wextra -Werror -I"$src" -I"$src/common" -I"$tmp/host" \
    -c "$probe" -o "$tmp/probe-host.o"
link_probe "$tmp/host" clang-${llvm_major} "$host" "$tmp/probe-host.o" "$tmp/probe-host" -ldl -pthread

run_host() { env -i HOME="$tmp" PATH=/usr/bin:/bin LC_ALL=C "$tmp/probe-host" "$@"; }
run_host "$tmp/anchor.der" "$tmp/foreign.der"
printf 'module: ps4kit:unknown\ntrust-policy: yes\ncritical: yes\n' > "$config"
run_host --reject-config
printf 'module: ps4kit:trust\ntrust-policy: yes\ncritical: yes\nserver-address: invalid\n' > "$config"
run_host --reject-config
printf 'module: ps4kit:trust\ntrust-policy: no\ncritical: yes\n' > "$config"
run_host --not-trusted
echo "Refus des configurations invalides et non approuvées : OK"

unset PKG_CONFIG_PATH
cat > "$tmp/orbis.ini" <<EOF
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
pkg-config = 'pkgconf'

[properties]
needs_exe_wrapper = true
pkg_config_libdir = '$target/lib/pkgconfig'

[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
EOF

for mode in debug release; do
    export PS4_KIT_MODE="$mode"
    build="$tmp/orbis-$mode"
    meson setup "$build" "$src" --cross-file "$tmp/orbis.ini" \
        --prefix /app0/ps4kit-proof "${options[@]}" -Duser_config=/app0/ps4kit-proof/empty-user \
        -Dtrust_paths=/app0/ps4kit-proof/share/anchors/anchor.pem --buildtype="$mode"
    ninja -C "$build" -j2 "${targets[@]}"
    for lang in c cpp; do
        driver="$sdk/bin/ps4-kit-cc"; std=c11; xlang=c
        if [ "$lang" = cpp ]; then driver="$sdk/bin/ps4-kit-c++"; std=c++20; xlang=c++; fi
        name="$tmp/probe-$mode-$lang"
        "$driver" -std="$std" -x "$xlang" -I"$src" -I"$src/common" -I"$build" \
            -c "$probe" -o "$name.o"
        link_probe "$build" "$driver" "$target" "$name.o" "$name"
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        grep -q ' T C_GetFunctionList$' "$name.symbols"
        grep -q ' T ps4kit_trust_get_function_list$' "$name.symbols"
        grep -q ' T _p11_kit_init$' "$name.symbols"
        if grep -q ' T p11_trust_module_init$' "$name.symbols"; then
            echo "Double constructeur trust : refus" >&2; exit 1
        fi
        OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$name" -out="$name.oelf" \
            --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    done
done
echo "p11-kit static trust : contrôle hôte et quatre OELF, sans serveur ni test console."
