#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 7 ] || { echo "Usage : $0 MODE full|decode SDK ARCHIVE AOM|- DAV1D OUTPUT" >&2; exit 2; }
mode=$1 profile=$2 sdk=$(realpath -e "$3") archive=$(realpath -e "$4") aom=$5 dav=$6 out=$7
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/libavif-closure.sh"
avif_closure "$mode" "$profile" "$sdk" "$aom" "$dav"
for path in "$sdk" "$archive" "$out" "$avif_dav" "${avif_aom:-$sdk}"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256")))' "$toolchain/libavif.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libavif-$version"; prefix="$out/prefix"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
  host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
  debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
  *) exit 2;;
esac
codec_aom=OFF
if [ "$profile" = full ]; then codec_aom=SYSTEM; fi
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_INSTALL_LIBDIR=lib \
 -DCMAKE_PROJECT_libavif_INCLUDE="$toolchain/avif-providers.cmake" -DAVIF_DAV1D_ROOT="$avif_dav" -DAVIF_AOM_ROOT="$avif_aom" \
 -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
 -DAVIF_CODEC_DAV1D=SYSTEM -DAVIF_CODEC_AOM="$codec_aom" -DAVIF_CODEC_AOM_DECODE=OFF -DAVIF_CODEC_AOM_ENCODE=ON \
 -DAVIF_CODEC_LIBGAV1=OFF -DAVIF_CODEC_RAV1E=OFF -DAVIF_CODEC_SVT=OFF -DAVIF_CODEC_AVM=OFF \
 -DAVIF_LIBYUV=OFF -DAVIF_LIBSHARPYUV=OFF -DAVIF_LIBXML2=OFF -DAVIF_ZLIBPNG=OFF -DAVIF_JPEG=OFF \
 -DAVIF_BUILD_TESTS=OFF -DAVIF_BUILD_APPS=OFF -DAVIF_BUILD_EXAMPLES=OFF -DAVIF_BUILD_MAN_PAGES=OFF >"$out/configure.log" 2>&1 || { cat "$out/configure.log"; exit 1; }
grep -F 'Codec enabled: dav1d (decode)' "$out/configure.log"
if [ "$profile" = full ]; then grep -F 'Codec enabled: aom (encode only)' "$out/configure.log"; elif grep -F 'Codec enabled: aom' "$out/configure.log"; then exit 1; fi
cmake --build "$out/build" --parallel "${JOBS:-2}" 2>&1 | tee "$out/make.log"
"$toolchain/package-libavif.sh" "$mode" "$profile" "$sdk" "$archive" "$aom" "$dav" "$out" "$prefix"
