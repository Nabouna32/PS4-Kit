#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
here=$(cd "$(dirname "$0")" && pwd -P)
source "$here/orbis-runtime.lock"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test "$(realpath -e "$sdk")" = "$sdk"
test "$(realpath -e "$archive")" = "$archive"
test "$(realpath -m "$out")" = "$out"
test ! -e "$out" && test ! -L "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$here/libdvbpsi.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
llvm="$(dirname "$sdk")/llvm-$LLVM_VERSION/bin"
export PATH="$llvm:/usr/bin:/bin"
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export AR="$llvm/llvm-ar" RANLIB="$llvm/llvm-ranlib" NM="$llvm/llvm-nm" STRIP="$llvm/llvm-strip"
export LC_ALL=C
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC="$llvm/clang" CFLAGS="-O2 -g0 -fPIC";;
 debug|release)
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$here/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc"
 args+=(--host=x86_64-unknown-freebsd12)
 if [ "$mode" = debug ]; then export CFLAGS="-O0 -g -fPIC"; else export CFLAGS="-O2 -fPIC"; fi;;
 *) exit 2;;
esac
mkdir "$out"
tar -xf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libdvbpsi-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
mkdir "$out/build" "$out/empty-pkgconfig"
export PKG_CONFIG_LIBDIR="$out/empty-pkgconfig"
export CFLAGS="$CFLAGS -fmacro-prefix-map=$src=libdvbpsi-$version"
(
 cd "$out/build"
 "$src/configure" "${args[@]}" --prefix=/usr --libdir=/usr/lib --disable-shared --enable-static --enable-release --disable-debug --disable-dependency-tracking
 make -C src -j"${JOBS:-4}"
 make -C src install DESTDIR="$out/stage"
)
stage="$out/stage/usr"
prefix="$out/prefix"
mkdir -p "$prefix/include" "$prefix/lib/pkgconfig" "$prefix/share/licenses/libdvbpsi"
cp -R "$stage/include/dvbpsi" "$prefix/include/"
cp "$stage/lib/libdvbpsi.a" "$prefix/lib/"
cp "$out/build/libdvbpsi.pc" "$prefix/lib/pkgconfig/"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' "$prefix/lib/pkgconfig/libdvbpsi.pc"
cp "$src/COPYING" "$src/AUTHORS" "$prefix/share/licenses/libdvbpsi/"
cp "$here/libdvbpsi.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libdvbpsi-profile"
if [[ $mode != host ]]; then
 printf '%s\n' "$sdksha" > "$prefix/share/sdk-manifest.sha256"
fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" || true)"
test -z "$(find "$prefix" -type l -print -quit)"
(cd "$prefix"; find . -type f ! -path './share/libdvbpsi-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libdvbpsi-artifacts.sha256)
echo "libdvbpsi $mode : archive statique et préfixe relocalisable"
