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
read -r version sha notice copying authors <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256","copying_sha256","authors_sha256")))' "$toolchain/soxr.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/soxr-$version-Source"
printf '%s  %s\n' "$notice" "$src/LICENCE" "$copying" "$src/COPYING.LGPL" "$authors" "$src/AUTHORS" | sha256sum -c -
patch -d "$src" -p1 --fuzz=0 <"$toolchain/soxr-0.1.3-simd-dispatch.patch"
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export LC_ALL=C
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake");;
 *) exit 2;;
esac
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
 "-DCMAKE_INSTALL_PREFIX=$out/prefix" "-DLIB_INSTALL_DIR=$out/prefix/lib" \
 "-DCMAKE_C_FLAGS=-mno-avx -mno-avx2" \
 -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTS=OFF -DBUILD_EXAMPLES=OFF -DWITH_OPENMP=OFF -DWITH_LSR_BINDINGS=OFF \
 -DWITH_VR32=ON -DWITH_CR32=ON -DWITH_CR64=ON -DWITH_CR32S=ON -DWITH_CR64S=ON -DWITH_PFFFT=ON -DWITH_AVFFT=OFF \
 -DWITH_DEV_TRACE=OFF -DWITH_DEV_GPROF=OFF
cfg="$out/build/soxr-config.h"
for feature in WITH_VR32 WITH_CR32 WITH_CR64 WITH_CR32S WITH_CR64S WITH_PFFFT WITH_HI_PREC_CLOCK; do grep -Fx "#define $feature 1" "$cfg"; done
for feature in AVCODEC_FOUND AVUTIL_FOUND WITH_DEV_TRACE; do grep -Fx "#define $feature 0" "$cfg"; done
cmake --build "$out/build" --parallel "${JOBS:-2}" 2>&1 | tee "$out/make.log"
cmake --install "$out/build"
test -s "$out/prefix/lib/libsoxr.a"

if [[ $mode != host ]]; then
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
 mkdir -p "$out/prefix/share"
 printf '%s\n' "$sdksha" >"$out/prefix/share/sdk-manifest.sha256"
fi
