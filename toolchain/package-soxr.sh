#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2")
case "$mode" in host|debug|release) ;; *) exit 2;; esac
toolchain=$(cd "$(dirname "$0")" && pwd)
prefix="$out/prefix"
src="$out/soxr-0.1.3-Source"
cfg="$out/build/soxr-config.h"
for feature in WITH_VR32 WITH_CR32 WITH_CR64 WITH_CR32S WITH_CR64S WITH_PFFFT WITH_HI_PREC_CLOCK; do grep -Fx "#define $feature 1" "$cfg"; done
for feature in AVCODEC_FOUND AVUTIL_FOUND WITH_DEV_TRACE; do grep -Fx "#define $feature 0" "$cfg"; done
grep -Fx 'BUILD_SHARED_LIBS:BOOL=OFF' "$out/build/CMakeCache.txt"
grep -Fx 'WITH_OPENMP:BOOL=OFF' "$out/build/CMakeCache.txt"
grep -Fx 'WITH_LSR_BINDINGS:BOOL=OFF' "$out/build/CMakeCache.txt"
python3 -B "$toolchain/check-soxr-simd.py" "$prefix/lib/libsoxr.a"
mkdir -p "$prefix/share/licenses/soxr" "$prefix/lib/cmake/soxr" "$prefix/lib/pkgconfig"
cp "$src/"{LICENCE,COPYING.LGPL,AUTHORS} "$prefix/share/licenses/soxr/"
python3 -B - "$src" "$prefix/share/licenses/soxr" <<'PY'
import re,sys
from pathlib import Path
src,out=map(Path,sys.argv[1:])
for name in ('pffft.c','pffft.h','fft4g.c','dbesi0.c'):
 data=(src/'src'/name).read_text()
 blocks=re.findall(r'/\*.*?\*/',data,re.S)
 if name.startswith('pffft'):
  notice=next(b for b in blocks if 'FFTPACK license:' in b)
 elif name=='fft4g.c':
  notice=blocks[0].split('Fast Fourier')[0]
 else:
  notice=blocks[0]
 (out/(name+'.notice')).write_text(notice+'\n')
PY
cp "$toolchain/soxr.lock.json" "$toolchain/soxr-0.1.3-simd-dispatch.patch" "$prefix/share/"
cp "$cfg" "$prefix/share/soxr-config.h"
printf '%s\n' "$mode" >"$prefix/share/soxr-profile"
cat > "$prefix/lib/pkgconfig/soxr.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: soxr
Description: SoX sample-rate converter
Version: 0.1.3
Libs: -L${libdir} -lsoxr
Libs.private: -lm
Cflags: -I${includedir}
PC
cp "$toolchain/soxr-config.cmake" "$prefix/lib/cmake/soxr/"
cat >"$out/version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/soxr/soxr-config-version.cmake" VERSION 0.1.3 COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/version.cmake"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . \( -name '*.so*' -o -name '*soxr-lsr*' \) -print -quit)"
 find . -type f ! -path './share/soxr-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/soxr-artifacts.sha256)
