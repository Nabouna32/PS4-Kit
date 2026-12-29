#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for lib in webp webpdecoder webpdemux webpmux sharpyuv; do test -s "$prefix/lib/lib$lib.a"; done
grep -Fx '#define WEBP_USE_THREAD 1' "$out/build/src/webp/config.h"
grep -Fx '#define WEBP_HAVE_SSE2 1' "$out/build/src/webp/config.h"
grep -Fx '#define WEBP_HAVE_SSE41 1' "$out/build/src/webp/config.h"
grep -Fx '#define WEBP_HAVE_AVX2 1' "$out/build/src/webp/config.h"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libwebp.a" >"$out/webp-defined.txt"
if grep -Eq ' [TDB] SharpYuvConvert$' "$out/webp-defined.txt"; then echo "SharpYUV dupliqué" >&2; exit 1; fi
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libwebp.a" >"$out/webp-undefined.txt"
grep -Eq ' U SharpYuvConvert$' "$out/webp-undefined.txt"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libsharpyuv.a" >"$out/sharpyuv-undefined.txt"
grep -Eq ' U pthread_mutex_lock$' "$out/sharpyuv-undefined.txt"
mkdir -p "$prefix/share/licenses/libwebp"
cp "$out/libwebp-1.6.0/"{COPYING,PATENTS,AUTHORS} "$prefix/share/licenses/libwebp/"
cp "$toolchain/libwebp.lock.json" "$prefix/share/"
cp "$toolchain/WebPProfile.cmake" "$prefix/share/WebP/cmake/"
printf '%s\n' "$mode" >"$prefix/share/libwebp-profile"
printf '%s\n' 'WebP 1.6.0 static PIC, encoder/decoder alternative, mux/demux/animation, SharpYUV, runtime SIMD SSE2/SSE4.1/AVX2 dispatch, threads and near-lossless; no CLI or external image providers.' >"$prefix/share/libwebp-build-contract"
for pc in "$prefix"/lib/pkgconfig/lib*.pc; do
    sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/^Requires.private: libsharpyuv$/Requires.private: libsharpyuv = 1.6.0/;s/^Requires.private: libwebp >= 0.2.0$/Requires.private: libwebp = 1.6.0/' "$pc"
    case "$(basename "$pc")" in
      libwebp.pc|libwebpdecoder.pc|libsharpyuv.pc) sed -i 's/^Libs.private:.*$/Libs.private: -lm -pthread/' "$pc";;
    esac
done
# Le SharpYUV compilé avec threads utilise réellement pthread_mutex_lock ;
# l'export upstream ne les déclare pas quand glibc les fournit implicitement.
config="$prefix/share/WebP/cmake/WebPConfig.cmake"
cp "$out/build/WebPConfig.cmake" "$config"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/WebPProfile.cmake")' "$config"
cat >>"$config" <<'CMAKE'

foreach(_webp_target sharpyuv webp webpdecoder)
  get_target_property(_webp_deps WebP::${_webp_target} INTERFACE_LINK_LIBRARIES)
  if(NOT "Threads::Threads" IN_LIST _webp_deps)
    set_property(TARGET WebP::${_webp_target} APPEND PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads)
  endif()
  if(NOT "m" IN_LIST _webp_deps)
    set_property(TARGET WebP::${_webp_target} APPEND PROPERTY INTERFACE_LINK_LIBRARIES m)
  endif()
endforeach()
if(TARGET WebP::webpmux)
  get_target_property(_webp_mux_alias WebP::webpmux ALIASED_TARGET)
  if(NOT _webp_mux_alias STREQUAL "WebP::libwebpmux")
    message(FATAL_ERROR "Fournisseur mux concurrent")
  endif()
else()
  add_library(WebP::webpmux ALIAS WebP::libwebpmux)
endif()
set(WebP_LIBRARIES WebP::webp)
set(WEBP_LIBRARIES WebP::webp)
if(NOT DEFINED WebP_FOUND)
  set(WebP_FOUND TRUE)
endif()
CMAKE
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/share/WebP/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/libwebp-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libwebp-artifacts.sha256)
