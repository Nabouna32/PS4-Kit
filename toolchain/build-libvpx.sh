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
read -r version commit sha license patents authors patchsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","commit","sha256","license_sha256","patents_sha256","authors_sha256","patch_sha256")))' "$toolchain/libvpx.lock.json")"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$toolchain/libvpx-1.17.0-orbis.patch" | sha256sum -c -
nasm -v | grep -F 'NASM version 3.01'
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libvpx-$commit"
printf '%s  %s\n' "$license" "$src/LICENSE" "$patents" "$src/PATENTS" "$authors" "$src/AUTHORS" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" <"$toolchain/libvpx-1.17.0-orbis.patch"
export LC_ALL=C
unset CC CXX LD AR AS STRIP CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export AR=llvm-ar-${llvm_major} STRIP=llvm-strip-${llvm_major}
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CXX=clang++-${llvm_major} LD=clang-${llvm_major}; args+=(--target=x86_64-linux-gcc);;
 debug|release) export PS4_KIT_MODE="$mode"; export CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++" LD="$sdk/bin/ps4-kit-cc"
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 args+=(--target=x86_64-orbis-gcc --disable-avx2 --disable-avx512)
 if [ "$mode" = debug ]; then args+=(--enable-debug --enable-optimizations --extra-cflags=-O2); fi;;
 *) exit 2;;
esac
mkdir "$out/build"
(
 cd "$out/build"
 "$src/configure" "${args[@]}" --prefix=/usr --as=nasm --enable-static --disable-shared --enable-pic \
  --enable-vp8 --enable-vp9 --enable-vp9-highbitdepth --enable-multithread --enable-runtime-cpu-detect \
  --enable-postproc --enable-vp9-postproc --enable-error-concealment \
  --disable-examples --disable-tools --disable-docs --disable-unit-tests --disable-webm-io --disable-libyuv \
  --disable-install-srcs --disable-install-bins --disable-install-docs --disable-debug-libs
 make -j"${JOBS:-2}" 2>&1 | tee "$out/make.log"
 if [ "$mode" != host ] && grep -F 'warning: stack frame size' "$out/make.log"; then
   echo "Pile libvpx cible supérieure au contrôle SDK" >&2; exit 1
 fi
 make install DESTDIR="$out/stage"
)
mv "$out/stage/usr" "$out/prefix"
test -s "$out/prefix/lib/libvpx.a"
if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 mkdir -p "$out/prefix/share"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
for feature in CONFIG_VP8_ENCODER CONFIG_VP8_DECODER CONFIG_VP9_ENCODER CONFIG_VP9_DECODER CONFIG_VP9_HIGHBITDEPTH CONFIG_MULTITHREAD CONFIG_RUNTIME_CPU_DETECT HAVE_X86_ASM; do
 grep -Fx "#define $feature 1" "$out/build/vpx_config.h"
done
if [ "$mode" != host ]; then
 for feature in HAVE_AVX2 HAVE_AVX512 HAVE_PTHREAD_SETNAME_NP; do grep -Fx "#define $feature 0" "$out/build/vpx_config.h"; done
fi
