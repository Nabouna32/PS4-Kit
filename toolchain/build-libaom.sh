#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice patents authors <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256","patents_sha256","authors_sha256")))' "$toolchain/libaom.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
nasm -v | grep -Fx 'NASM version 3.01'
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libaom-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE" "$patents" "$src/PATENTS" "$authors" "$src/AUTHORS" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}" -DENABLE_AVX2=OFF -DENABLE_AVX512=OFF -DCONFIG_OS_SUPPORT=1);;
 *) exit 2;;
esac
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
if [ "$mode" = debug ]; then args+=("-DCMAKE_C_FLAGS_DEBUG=-g -O2" "-DCMAKE_CXX_FLAGS_DEBUG=-g -O2"); fi
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_INSTALL_PREFIX="$out/prefix" \
 -DAOM_TARGET_CPU=x86_64 -DENABLE_NASM=ON -DBUILD_SHARED_LIBS=OFF -DCONFIG_PIC=1 \
 -DCONFIG_AV1_ENCODER=1 -DCONFIG_AV1_DECODER=1 -DCONFIG_AV1_HIGHBITDEPTH=1 \
 -DCONFIG_MULTITHREAD=1 -DCONFIG_RUNTIME_CPU_DETECT=1 \
 -DENABLE_TESTS=OFF -DENABLE_DOCS=OFF -DENABLE_APPS=OFF -DENABLE_TOOLS=OFF -DENABLE_EXAMPLES=OFF
cfg="$out/build/config/aom_config.h"
for feature in CONFIG_AV1_ENCODER CONFIG_AV1_DECODER CONFIG_AV1_HIGHBITDEPTH CONFIG_MULTITHREAD CONFIG_RUNTIME_CPU_DETECT CONFIG_OS_SUPPORT CONFIG_PIC HAVE_PTHREAD_H; do
 grep -Fx "#define $feature 1" "$cfg"
done
if [ "$mode" != host ]; then
 for feature in HAVE_AVX2 HAVE_AVX512; do grep -Fx "#define $feature 0" "$cfg"; done
fi
cmake --build "$out/build" --parallel "${JOBS:-3}" 2>&1 | tee "$out/make.log"
if [ "$mode" != host ] && grep -F 'warning: stack frame size' "$out/make.log"; then echo "Avertissement de pile pendant compilation libaom" >&2; exit 1; fi
cmake --install "$out/build"
test -s "$out/prefix/lib/libaom.a"
if [ "$mode" != host ]; then python3 -B "$toolchain/check-libaom-stack.py" "$out/prefix/lib/libaom.a" | tee "$out/stack-audit.log"; fi
if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 mkdir -p "$out/prefix/share"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
mkdir -p "$out/prefix/share/licenses/libaom"
cp "$src/"{LICENSE,PATENTS,AUTHORS} "$out/prefix/share/licenses/libaom/"
