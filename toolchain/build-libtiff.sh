#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE OUT ZLIB XZ ZSTD JPEG WEBP [LERC LIBDEFLATE]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4 zlib=$(realpath -e "$5") xz=$(realpath -e "$6") zstd=$(realpath -e "$7") jpeg=$(realpath -e "$8") webp=$(realpath -e "$9")
extra=()
rich_args=(-Dlibdeflate=OFF -Dlerc=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Deflate=ON -DCMAKE_DISABLE_FIND_PACKAGE_LERC=ON)
profile=core
if [ "$#" = 11 ]; then
 lerc=$(realpath -e "${10}"); libdeflate=$(realpath -e "${11}")
 extra=("$lerc" "$libdeflate")
 rich_args=(-Dlibdeflate=ON -Dlerc=ON "-DDeflate_LIBRARY=$libdeflate/lib/libdeflate.a" "-DDeflate_INCLUDE_DIR=$libdeflate/include" "-DLERC_LIBRARY=$lerc/lib/libLerc.a" "-DLERC_INCLUDE_DIR=$lerc/include")
 profile=rich
fi
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out" "$zlib" "$xz" "$zstd" "$jpeg" "$webp" "${extra[@]}"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice patchsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"],j["webp_config_patch_sha256"])' "$toolchain/libtiff.lock.json")"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$toolchain/libtiff-4.7.2-webp-config.patch" | sha256sum -c -
mkdir "$out"
"$toolchain/check-libtiff-providers.sh" "$mode" "$sdk" "$zlib" "$xz" "$zstd" "$jpeg" "$webp" "${extra[@]}" >"$out/providers.identity"
printf '%s\n' "$profile" >"$out/feature-profile"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/tiff-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE.md" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" <"$toolchain/libtiff-4.7.2-webp-config.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export PKG_CONFIG_LIBDIR="$zlib/lib/pkgconfig:$xz/lib/pkgconfig:$zstd/lib/pkgconfig:$jpeg/lib/pkgconfig:$webp/lib/pkgconfig"
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}" -DHAVE_MMAP=OFF);;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DBUILD_SHARED_LIBS=OFF -Dtiff-static=ON -Dtiff-cxx=ON -Dtiff-install=ON \
    -Dtiff-tools=OFF -Dtiff-tests=OFF -Dtiff-contrib=OFF -Dtiff-docs=OFF -Dtiff-deprecated=OFF -Dtiff-opengl=OFF \
    -Dzlib=ON -Dpixarlog=ON -Djpeg=ON -Djpeg-prefer-standard=ON -Dold-jpeg=ON -Dlzma=ON -Dzstd=ON -Dwebp=ON \
    "${rich_args[@]}" -Djbig=OFF -DCMAKE_DISABLE_FIND_PACKAGE_JBIG=ON \
    -DCMAKE_DISABLE_FIND_PACKAGE_OpenGL=ON -DCMAKE_DISABLE_FIND_PACKAGE_GLUT=ON \
    -DZLIB_USE_STATIC_LIBS=ON "-DZLIB_ROOT=$zlib" "-DZLIB_LIBRARY_RELEASE=$zlib/lib/libz.a" "-DZLIB_LIBRARY_DEBUG=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
    "-DJPEG_LIBRARY=$jpeg/lib/libjpeg.a" "-DJPEG_INCLUDE_DIR=$jpeg/include" \
    "-DLIBLZMA_LIBRARY=$xz/lib/liblzma.a" "-DLIBLZMA_INCLUDE_DIR=$xz/include" \
    "-DZSTD_LIBRARY=$zstd/lib/libzstd.a" "-DZSTD_INCLUDE_DIR=$zstd/include" \
    "-DTIFF_KIT_WEBP_ROOT=$webp" "-DWebP_DIR=$webp/share/WebP/cmake" \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_CXX_STANDARD=17 -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libtiff.a"
test -s "$out/prefix/lib/libtiffxx.a"
for feature in ZIP JPEG LZMA ZSTD WEBP PIXARLOG; do
 grep -Eq "^#define ${feature}_SUPPORT 1" "$out/build/libtiff/tif_config.h" "$out/build/libtiff/tiffconf.h"
done
grep -Fx "#define HAVE_JPEGTURBO_DUAL_MODE_8_12 1" "$out/build/libtiff/tif_config.h"
if [ "$profile" = rich ]; then
 for feature in LIBDEFLATE LERC; do
  grep -Eq "^#define ${feature}_SUPPORT 1" "$out/build/libtiff/tif_config.h" "$out/build/libtiff/tiffconf.h"
 done
fi
