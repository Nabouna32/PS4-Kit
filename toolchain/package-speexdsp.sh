#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2")
case "$mode" in host|debug|release) ;; *) exit 2;; esac
prefix="$out/prefix"
grep -Fx "$mode" "$out/build-profile"
for feature in FLOATING_POINT USE_SSE USE_SSE2 USE_SMALLFT; do
 grep -E "^#define $feature([[:space:]]|$)" "$out/build/config.h"
done
toolchain=$(cd "$(dirname "$0")" && pwd)
read -r version notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["license_sha256"])' "$toolchain/speexdsp.lock.json")"
printf '%s  %s\n' "$notice" "$prefix/share/licenses/speexdsp/COPYING" | sha256sum -c -
llvm-ar-${llvm_major} t "$prefix/lib/libspeexdsp.a" >"$out/package-members.txt"
test -s "$out/package-members.txt"
if grep -Ev '^[a-zA-Z0-9_]+[.]([cSs][.])?(o|obj)$' "$out/package-members.txt"; then exit 1; fi
rm "$prefix/lib/libspeexdsp.la" "$prefix/share/doc/speexdsp/manual.pdf"
rmdir "$prefix/share/doc/speexdsp" "$prefix/share/doc"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/SpeexDSP"
cp "$toolchain/speexdsp.lock.json" "$prefix/share/"
printf '%s\n' "$mode" >"$prefix/share/speexdsp-profile"
cat >"$prefix/lib/pkgconfig/speexdsp.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: speexdsp
Description: Speex audio processing library
Version: 1.2.1
Libs: -L${libdir} -lspeexdsp
Libs.private: -lm
Cflags: -I${includedir}
PC
sed -i 's/\\$/$/g' "$prefix/lib/pkgconfig/speexdsp.pc"
cp "$toolchain/SpeexDSPConfig.cmake" "$prefix/lib/cmake/SpeexDSP/"
cat >"$out/speexdsp-version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/SpeexDSP/SpeexDSPConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/speexdsp-version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test ! -d bin
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/speexdsp-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/speexdsp-artifacts.sha256
)
