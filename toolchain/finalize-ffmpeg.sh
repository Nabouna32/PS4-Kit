#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
[ "$#" = 1 ] || { echo "Usage : $0 OUTPUT" >&2; exit 2; }
out=$1 prefix=$1/prefix
test ! -e "$prefix/share/ffmpeg-artifacts.sha256"
toolchain=$(cd "$(dirname "$0")" && pwd)
python3 "$toolchain/relocate-ffmpeg-pc.py" "$prefix"
mkdir -p "$prefix/lib/cmake/FFmpeg"
cp "$toolchain/FFmpegConfig.cmake" "$prefix/lib/cmake/FFmpeg/"
cat > "$prefix/lib/cmake/FFmpeg/FFmpegConfigVersion.cmake" <<'EOF'
set(PACKAGE_VERSION "9.1")
if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_EXACT TRUE)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
else()
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
endif()
EOF
# Configuration effective des composants, sans chemins locaux.
cp "$out/build/config_components.h" "$prefix/share/ffmpeg-config-components.h"
grep -E '^#define (CONFIG_(GPL|VERSION3|NONFREE|OPENSSL|LIBDAV1D|LIBAOM|LIBVPX|LIBOPUS|LIBVORBIS|LIBSOXR|LIBASS|ZLIB|BZLIB|LZMA|ICONV|RUNTIME_CPUDETECT)|HAVE_(X86ASM|PTHREADS)) ' "$out/build/config.h" > "$prefix/share/ffmpeg-config-profile"
cat > "$prefix/share/ffmpeg-build-contract" <<EOF
FFmpeg 9.1, static, explicit LGPLv3 or GPLv3, nonfree disabled, no autodetection.
NASM 3.01, clang/LLVM $LLVM_VERSION, native HTTP(S)/OpenSSL, libdav1d, zlib, bzip2, xz, iconv, pthreads.
No CLI, libavdevice, libpostproc or libcurl transport. No guarantee of PS4 runtime.
EOF
if [ -e "$prefix/share/ffmpeg-feature-profile" ]; then
    cat >> "$prefix/share/ffmpeg-build-contract" <<'EOF'
Rich profile: zlib 1.4, libaom encoder, libvpx, libopus, libvorbis, libsoxr and libass explicit.
No automatic SDK migration; exact provider manifests.
EOF
fi
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/ffmpeg-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/ffmpeg-artifacts.sha256
)
