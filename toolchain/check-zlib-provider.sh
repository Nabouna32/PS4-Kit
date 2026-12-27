#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Imprime une identité relocalisable de la fermeture zlib explicitement sélectionnée.
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE PREFIX_ZLIB" >&2; exit 2; }
mode=$1
prefix=$(realpath -e "$2")
root=$(cd "$(dirname "$0")/.." && pwd)
case "$mode" in
 host)
    (cd "$prefix"; sha256sum --quiet -c share/zlib-artifacts.sha256)
    read -r expected_version source_sha <<< "$(python3 -B -c 'import json,sys; z=json.load(open(sys.argv[1]))["zlib"]; print(z["version"],z["sha512"])' "$root/gpu/orbis-mesa.lock.json")"
    grep -Fx "$source_sha  zlib-$expected_version.tar.xz" "$prefix/share/zlib-source.sha512" >/dev/null
    ;;
 debug|release)
    python3 -B "$root/toolchain/verify-orbis-sdk.py" --output "$prefix" >&2
    expected_version=$(sed -n 's/^#define ZLIB_VERSION "\([^"]*\)"/\1/p' "$prefix/include/zlib.h")
    ;;
 *) echo "Mode zlib inconnu" >&2; exit 2;;
esac
test -n "$expected_version"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
test "$(realpath "$(pkg-config --path zlib)")" = "$prefix/lib/pkgconfig/zlib.pc"
test "$(realpath "$(pkg-config --variable=libdir zlib)")" = "$prefix/lib"
test "$(realpath "$(pkg-config --variable=includedir zlib)")" = "$prefix/include"
pkg-config --exact-version="$expected_version" zlib
test "$(sed -n 's/^#define ZLIB_VERSION "\([^"]*\)"/\1/p' "$prefix/include/zlib.h")" = "$expected_version"
test -s "$prefix/lib/libz.a" && test -s "$prefix/include/zconf.h"
printf 'version %s\n' "$expected_version"
(cd "$prefix"; sha256sum lib/libz.a include/zlib.h include/zconf.h)
