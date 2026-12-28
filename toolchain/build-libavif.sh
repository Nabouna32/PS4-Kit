#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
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
  host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22 -DCMAKE_BUILD_TYPE=Release);;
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
cmake --install "$out/build"
test -s "$prefix/lib/libavif.a"
llvm-nm-22 --defined-only "$prefix/lib/libavif.a" >"$out/defined.txt"
llvm-nm-22 --undefined-only "$prefix/lib/libavif.a" >"$out/undefined.txt"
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
