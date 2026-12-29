#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Fournisseur hôte réservé aux qualifications, distinct du SDK Orbis.
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 ARCHIVE_ZLIB OUTPUT" >&2; exit 2; }
archive=$(realpath -e "$1")
out=$(realpath -m "$2")
test ! -e "$out"
root=$(cd "$(dirname "$0")/.." && pwd)
lock="$root/gpu/orbis-mesa.lock.json"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; z=json.load(open(sys.argv[1]))["zlib"]; print(z["version"],z["sha512"],z["license_sha256"])' "$lock")"
printf '%s  %s\n' "$sha" "$archive" | sha512sum -c -
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
source="$out/zlib-$version"
printf '%s  %s\n' "$notice" "$source/LICENSE" | sha256sum -c -
cmake -S "$source" -B "$out/build" -G Ninja -DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release -DZLIB_BUILD_TESTING=OFF -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_STATIC=ON -DZLIB_INSTALL=OFF
cmake --build "$out/build" --target zlibstatic --parallel "${JOBS:-2}"
prefix="$out/prefix"
mkdir -p "$prefix/include" "$prefix/lib/pkgconfig" "$prefix/share/licenses"
cp "$source/zlib.h" "$out/build/zconf.h" "$prefix/include/"
cp "$out/build/libz.a" "$prefix/lib/"
cp "$source/LICENSE" "$prefix/share/licenses/zlib-LICENSE"
sed 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$out/build/zlib.pc" > "$prefix/lib/pkgconfig/zlib.pc"
printf '%s  %s\n' "$sha" "zlib-$version.tar.xz" > "$prefix/share/zlib-source.sha512"
(cd "$prefix"; sha256sum include/zlib.h include/zconf.h lib/libz.a lib/pkgconfig/zlib.pc share/licenses/zlib-LICENSE share/zlib-source.sha512 > share/zlib-artifacts.sha256)
env -u PKG_CONFIG_PATH -u PKG_CONFIG_SYSROOT_DIR PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" pkg-config --exact-version="$version" zlib
