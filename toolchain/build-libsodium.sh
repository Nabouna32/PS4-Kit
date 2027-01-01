#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test "$(realpath -e "$sdk")" = "$sdk"
test "$(realpath -e "$archive")" = "$archive"
test "$(realpath -m "$out")" = "$out"
test ! -e "$out" && test ! -L "$out"
read -r version sha notice authors patchsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256","authors_sha256","patch_sha256")))' "$toolchain/libsodium.lock.json")"
patch_file="$toolchain/libsodium-1.0.23-orbis-profile.patch"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$patch_file" | sha256sum -c -
sdksha=
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libsodium-stable"
printf '%s  %s\n' "$notice" "$src/LICENSE" "$authors" "$src/AUTHORS" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" < "$patch_file"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export AR=llvm-ar-$major RANLIB=llvm-ranlib-$major NM=llvm-nm-$major STRIP=llvm-strip-$major
args=()
if [[ $mode == host ]]; then
 unset PS4_KIT_MODE
 export CC=clang-$major CFLAGS="-O2 -fPIC"
else
 export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CPPFLAGS="-DPS4_KIT_ORBIS=1"
 export CFLAGS="-O2 -fPIC"
 [[ $mode != debug ]] || CFLAGS="$CFLAGS -g"
 args+=(--build="$(gcc -dumpmachine)" --host=x86_64-pc-freebsd12)
 # Contrat réel : déclaration et disponibilité du fournisseur d'entropie.
 printf '#include <sys/random.h>\nssize_t f(void *p){return getrandom(p,16,0);}\n' | "$CC" -x c -Werror=implicit-function-declaration -fsyntax-only -
fi
export CFLAGS="$CFLAGS -ffile-prefix-map=$out=libsodium-$version"
mkdir "$out/build"
(
 cd "$out/build"
 "$src/configure" "${args[@]}" --prefix=/usr --libdir=/usr/lib --disable-shared --enable-static --with-pic --enable-minimal --disable-asm --disable-pie --with-pthreads
 make -j"${JOBS:-$(nproc)}" -C src/libsodium
 make -C src/libsodium install DESTDIR="$out/stage"
)
bash "$toolchain/package-libsodium.sh" "$mode" "$sdk" "$out" "$sdksha"
