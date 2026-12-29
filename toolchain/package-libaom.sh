#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2")
case "$mode" in host|debug|release) ;; *) exit 2;; esac
prefix="$out/prefix"
cache="$out/build/CMakeCache.txt"
case "$mode" in
 host) grep -Fx 'CMAKE_BUILD_TYPE:STRING=Release' "$cache"; if grep -q '^CMAKE_TOOLCHAIN_FILE:' "$cache"; then exit 1; fi;;
 debug|release) grep -Fx "CMAKE_BUILD_TYPE:STRING=${mode^}" "$cache"; grep -q '^CMAKE_TOOLCHAIN_FILE:FILEPATH=' "$cache";;
esac
cfg="$out/build/config/aom_config.h"
for feature in CONFIG_AV1_ENCODER CONFIG_AV1_DECODER CONFIG_AV1_HIGHBITDEPTH CONFIG_MULTITHREAD CONFIG_RUNTIME_CPU_DETECT CONFIG_OS_SUPPORT CONFIG_PIC HAVE_PTHREAD_H; do
 grep -Fx "#define $feature 1" "$cfg"
done
if [ "$mode" != host ]; then
 for feature in HAVE_AVX2 HAVE_AVX512; do grep -Fx "#define $feature 0" "$cfg"; done
fi
toolchain=$(cd "$(dirname "$0")" && pwd)
read -r version notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["license_sha256"])' "$toolchain/libaom.lock.json")"
printf '%s  %s\n' "$notice" "$prefix/share/licenses/libaom/LICENSE" | sha256sum -c -
llvm-ar-${llvm_major} t "$prefix/lib/libaom.a" >"$out/package-members.txt"
test -s "$out/package-members.txt"
if [ "$mode" != host ] && grep -Ei 'avx2|avx512' "$out/package-members.txt"; then exit 1; fi
if grep -Ev '^[a-zA-Z0-9_]+[.]((c|S|s|asm)[.])?(o|obj)$' "$out/package-members.txt"; then exit 1; fi
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/AOM"
cp "$toolchain/libaom.lock.json" "$prefix/share/"
cp "$cfg" "$prefix/share/aom-config.h"
printf '%s\n' "$mode" >"$prefix/share/aom-profile"
cat >"$prefix/lib/pkgconfig/aom.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: aom
Description: AV1 reference codec
Version: 3.15.3
Libs: -L${libdir} -laom
Libs.private: -lm -pthread
Cflags: -I${includedir}
PC
sed -i 's/\\$/$/g' "$prefix/lib/pkgconfig/aom.pc"
cp "$toolchain/AOMConfig.cmake" "$prefix/lib/cmake/AOM/"
cat >"$out/aom-version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/AOM/AOMConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/aom-version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test ! -d bin
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/aom-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/aom-artifacts.sha256
)
