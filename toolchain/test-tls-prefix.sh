#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/tls-profile")" = "$mode"
cmp "$prefix/share/tls-sources.sha256" "$toolchain/tls-sources.sha256"
for adaptation in p11-kit-0.26.6-static.patch gnutls-3.8.14-warning-flags.patch libunistring-1.5-orbis-locale.patch filter-gnulib-warning-flags.py; do
    cmp "$prefix/share/$adaptation" "$toolchain/$adaptation"
done
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/tls-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/tls-artifacts.sha256)"
    sha256sum --quiet -c share/tls-artifacts.sha256
)
for lib in gmp nettle hogweed tasn1 unistring idn2 p11-kit gnutls; do
    test -s "$prefix/lib/lib$lib.a"
done
for name in gmp-6.3.0 nettle-3.10.2 libtasn1-4.21.0 libunistring-1.5 libidn2-2.3.8; do
    test -s "$(find "$prefix/share/licenses/$name" -type f -name 'COPYING*' -print -quit)"
done
test -s "$prefix/share/licenses/p11-kit-COPYING"
test -s "$prefix/share/licenses/gnutls-COPYING.LESSERv2"
test ! -e "$prefix/share/anchors/root.pem"
if [ -n "$(find "$prefix" -type f \( -name '*.la' -o -name '*.so' -o -name '*.so.*' \) -print -quit)" ]; then
    echo "La distribution doit rester statique" >&2
    exit 1
fi
if [ "$mode" = host ]; then
    test "$(cat "$prefix/share/tls-runtime-prefix")" = "$prefix"
    "$toolchain/test-gnutls-static.sh" host "$sdk" "$prefix" "$prefix" "$prefix" "$prefix" "$prefix" "$fself"
else
    # Déplacement du préfixe de compilation, pas du chemin embarqué des ancres.
    relocated=$(mktemp -d)
    trap 'rm -rf "$relocated"' EXIT
    cp -a "$prefix/." "$relocated/"
    export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$relocated/lib/pkgconfig"
    unset PKG_CONFIG_SYSROOT_DIR
    flags=$(pkg-config --static --cflags --libs gnutls)
    [[ "$flags" != *"$prefix"* && "$flags" = *"$relocated"* ]]
    "$toolchain/test-gnutls-static.sh" "$mode" "$sdk" "$relocated" "$relocated" "$relocated" "$relocated" "$relocated" "$fself"
fi
