#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 8 ] || [ "$#" = 10 ]; } || { echo "Usage : $0 MODE BUILD_OUTPUT SDK ZLIB XZ ZSTD JPEG WEBP [LERC LIBDEFLATE]" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") sdk=$3 zlib=$4 xz=$5 zstd=$6 jpeg=$7 webp=$8 prefix=$2/prefix
extra=()
profile=core
if [ "$#" = 10 ]; then extra=("$9" "${10}"); profile=rich; fi
if [ -e "$out/feature-profile" ]; then grep -Fx "$profile" "$out/feature-profile"; else test "$profile" = core; fi
toolchain=$(cd "$(dirname "$0")" && pwd)
"$toolchain/check-libtiff-providers.sh" "$mode" "$sdk" "$zlib" "$xz" "$zstd" "$jpeg" "$webp" "${extra[@]}" | cmp - "$out/providers.identity"
test -s "$prefix/lib/libtiff.a" && test -s "$prefix/lib/libtiffxx.a"
for feature in ZIP JPEG LZMA ZSTD WEBP PIXARLOG; do
 grep -Eq "^#define ${feature}_SUPPORT 1" "$out/build/libtiff/tif_config.h" "$out/build/libtiff/tiffconf.h"
done
grep -Fx '#define HAVE_JPEGTURBO_DUAL_MODE_8_12 1' "$out/build/libtiff/tif_config.h"
if [ "$profile" = rich ]; then
 for feature in LIBDEFLATE LERC; do
  grep -Eq "^#define ${feature}_SUPPORT 1" "$out/build/libtiff/tif_config.h" "$out/build/libtiff/tiffconf.h"
 done
fi
mkdir -p "$prefix/share/licenses/libtiff"
cp "$out/tiff-4.7.2/LICENSE.md" "$prefix/share/licenses/libtiff/"
cp "$toolchain/libtiff.lock.json" "$toolchain/libtiff-4.7.2-webp-config.patch" "$prefix/share/"
if [[ "${PS4_KIT_TIFF_CLOSURE:-historical}" == active* ]]; then
 cp "$toolchain/libtiff-active-providers.json" "$prefix/share/"
fi
if [ "${PS4_KIT_TIFF_CLOSURE:-historical}" = active-rich ]; then
 cp "$toolchain/libtiff-rich-active-providers.json" "$prefix/share/"
fi
cp "$out/providers.identity" "$prefix/share/libtiff-providers.identity"
printf '%s\n' "$mode" >"$prefix/share/libtiff-profile"
printf '%s\n' "$profile" >"$prefix/share/libtiff-feature-profile"
if [ "$profile" = rich ]; then
 printf '%s\n' 'LibTIFF 4.7.2 static C/C++ PIC with additional LERC and libdeflate; target mmap disabled; no JBIG or CLI.' >"$prefix/share/libtiff-build-contract"
else
 printf '%s\n' 'LibTIFF 4.7.2 static C/C++ PIC, internal codecs plus zlib/XZ/Zstd/JPEG/WebP exact, JPEG 8/12 dual mode; target mmap disabled explicitly; no LERC/libdeflate/JBIG or CLI.' >"$prefix/share/libtiff-build-contract"
fi
# Upstream export statique dépend de cibles non importées et de chemins de libm.
# Ne pas conserver ce mécanisme incomplet : un seul contrat de fermeture exact.
rm "$prefix/lib/cmake/tiff/tiff-targets.cmake" "$prefix/lib/cmake/tiff/tiff-targets-${mode/host/release}.cmake"
cp "$toolchain/tiff-config.cmake" "$prefix/lib/cmake/tiff/"
# Version du package amont conservée.
cat >"$prefix/lib/pkgconfig/libtiff-4.pc" <<'PC'
prefix=${pcfiledir}/../..
exec_prefix=${prefix}
libdir=${prefix}/lib
includedir=${prefix}/include

Name: libtiff
Description: TIFF static image codec
Version: 4.7.2
Libs: -L${libdir} -ltiff
Requires.private: zlib = 1.4, libjpeg = 3.2.2, liblzma = 5.8.5, libzstd = 1.6.0, libwebp = 1.6.0
Libs.private: -lm
Cflags: -I${includedir}
PC
if [ "$profile" = rich ]; then
 sed -i '/^Requires.private:/s/$/, Lerc = 4.3.1, libdeflate = 1.27/' "$prefix/lib/pkgconfig/libtiff-4.pc"
fi
cat >"$prefix/lib/pkgconfig/libtiffxx-4.pc" <<'PC'
prefix=${pcfiledir}/../..
exec_prefix=${prefix}
libdir=${prefix}/lib
includedir=${prefix}/include

Name: libtiffxx
Description: TIFF C++ stream API
Version: 4.7.2
Libs: -L${libdir} -ltiffxx
Requires.private: libtiff-4 = 4.7.2
Cflags: -I${includedir}
PC
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libtiff.a" >"$out/defined.txt"
if grep -Eq ' [TDB] (inflate|deflate|ZSTD_decompress|lzma_code|jpeg_read_scanlines|WebPDecodeRGBA|SharpYuvConvert|lerc_encode|libdeflate_zlib_compress)$' "$out/defined.txt"; then
 echo "Codec générique dupliqué dans TIFF" >&2; exit 1
fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/libtiff-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libtiff-artifacts.sha256)
