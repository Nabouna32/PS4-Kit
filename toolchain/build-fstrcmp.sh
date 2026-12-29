#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice ltpatch workspacepatch <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"],j["lt_init_patch_sha256"],j["call_workspace_patch_sha256"])' "$toolchain/fstrcmp.lock.json")"
printf '%s  %s\n' "$sha" "$archive" "$ltpatch" "$toolchain/fstrcmp-0.7.D001-lt-init.patch" "$workspacepatch" "$toolchain/fstrcmp-0.7.D001-call-workspace.patch" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/fstrcmp-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
for patch in "$toolchain"/fstrcmp-0.7.D001-{lt-init,call-workspace}.patch; do
    patch -p1 --fuzz=0 -d "$src" < "$patch"
done
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
build=$(gcc -dumpmachine)
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CFLAGS="-O2 -fPIC"; host=$build;;
 debug|release) export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CFLAGS="-fPIC"; host=x86_64-unknown-freebsd12;;
 *) exit 2;;
esac
test "$(autoconf --version | sed -n '1s/.* //p')" = 2.72
libtoolize --version | sed -n '1p' | grep -Eq 'GNU libtool[^)]*\) 2[.]5[.]4([[:space:]]|$)'
(cd "$src"
 autoreconf -vif
 ./configure --build="$build" --host="$host" --prefix="$out/prefix" --libdir="$out/prefix/lib" --disable-shared --enable-static
 make -j"${JOBS:-2}" lib/libfstrcmp.la LDFLAGS=-static
 make install-include install-libdir LDFLAGS=-static)
test -s "$out/prefix/lib/libfstrcmp.a"
test -s "$out/prefix/include/fstrcmp.h"
test -s "$out/prefix/lib/pkgconfig/fstrcmp.pc"
