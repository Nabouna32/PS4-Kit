#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 8 ] || { echo "Usage : $0 MODE full|decode SDK ARCHIVE AOM|- DAV1D BUILD_OUTPUT PREFIX_NEUF" >&2; exit 2; }
mode=$1 profile=$2 sdk=$(realpath -e "$3") archive=$(realpath -e "$4") aom=$5 dav=$6 out=$(realpath -e "$7") prefix=$8
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/libavif-closure.sh"
avif_closure "$mode" "$profile" "$sdk" "$aom" "$dav"
[[ "$prefix" =~ ^/[a-zA-Z0-9._/-]+$ ]]
test ! -e "$prefix" && test ! -L "$prefix"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256")))' "$toolchain/libavif.lock.json")"
src="$out/libavif-$version"
printf '%s  %s\n' "$sha" "$archive" "$notice" "$src/LICENSE" | sha256sum -c -
cache="$out/build/CMakeCache.txt"
build_type="${mode^}"
[ "$mode" != host ] || build_type=Release
grep -Fx "CMAKE_BUILD_TYPE:STRING=$build_type" "$cache"
grep -Fx 'AVIF_CODEC_DAV1D:STRING=SYSTEM' "$cache"
grep -Fx "AVIF_DAV1D_ROOT:UNINITIALIZED=$avif_dav" "$cache"
grep -Fx "AVIF_AOM_ROOT:UNINITIALIZED=$avif_aom" "$cache"
if [ "$mode" != host ]; then grep -Fx "CMAKE_TOOLCHAIN_FILE:FILEPATH=$sdk/cmake/ps4-kit.cmake" "$cache"; fi
grep -F 'Codec enabled: dav1d (decode)' "$out/configure.log"
if [ "$profile" = full ]; then
    grep -Fx 'AVIF_CODEC_AOM:STRING=SYSTEM' "$cache"
    grep -F 'Codec enabled: aom (encode only)' "$out/configure.log"
else
    grep -Fx 'AVIF_CODEC_AOM:STRING=OFF' "$cache"
fi
cmake --install "$out/build" --prefix "$prefix"
test -s "$prefix/lib/libavif.a"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libavif.a" >"$out/defined.txt"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libavif.a" >"$out/undefined.txt"
grep -E ' T avifDecoderReadMemory$' "$out/defined.txt"
grep -E ' U dav1d_open$' "$out/undefined.txt"
if grep -E ' [Tt] (dav1d_open|aom_codec_enc_init_ver|aom_codec_dec_init_ver)$' "$out/defined.txt"; then exit 1; fi
if [ "$profile" = full ]; then grep -E ' U aom_codec_enc_init_ver$' "$out/undefined.txt"; elif grep -E ' U aom_' "$out/undefined.txt"; then exit 1; fi
if grep -E ' U aom_codec_dec_init_ver$' "$out/undefined.txt"; then exit 1; fi
pc="$prefix/lib/pkgconfig/libavif.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|; s|^Libs.private:.*|Libs.private: -lm -pthread|' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/libavif"
cp "$src/LICENSE" "$prefix/share/licenses/libavif-LICENSE"
cp "$src/third_party/libyuv/AUTHORS" "$prefix/share/licenses/libavif-libyuv-AUTHORS"
cp "$toolchain/libavif.lock.json" "$prefix/share/"
cp "$toolchain/libavif-config.cmake" "$toolchain/libavif-config-version.cmake" "$prefix/lib/cmake/libavif/"
printf '%s\n' "$mode" >"$prefix/share/libavif-profile"
printf '%s\n' "$profile" >"$prefix/share/libavif-feature-profile"
printf '%s\n' "$avif_manifest_data" >"$prefix/share/libavif-dependencies.sha256"
printf '%s\n' "$sha  libavif-v$version.tar.gz" >"$prefix/share/libavif-source.sha256"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find lib -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libavif-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum >share/libavif-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$avif_pc"
pkg-config --exact-version="$version" libavif
pkg-config --static --cflags --libs libavif
