#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
read -r version commit <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["commit"])' "$toolchain/libvpx.lock.json")"
src="$out/libvpx-$commit"
test -s "$prefix/lib/libvpx.a"
for feature in CONFIG_VP8_ENCODER CONFIG_VP8_DECODER CONFIG_VP9_ENCODER CONFIG_VP9_DECODER CONFIG_VP9_HIGHBITDEPTH CONFIG_MULTITHREAD CONFIG_RUNTIME_CPU_DETECT HAVE_X86_ASM; do
 grep -Fx "#define $feature 1" "$out/build/vpx_config.h"
done
case "$mode" in
 host) ;;
 debug|release)
  for feature in HAVE_AVX2 HAVE_AVX512 HAVE_PTHREAD_SETNAME_NP; do grep -Fx "#define $feature 0" "$out/build/vpx_config.h"; done
  if [ "$mode" = debug ]; then
   grep -Fx '#define CONFIG_DEBUG 1' "$out/build/vpx_config.h"
   grep '^CFLAGS' "$out/build/libs-x86_64-orbis-gcc.mk" | grep -F -- '-O2'
  fi;;
 *) exit 2;;
esac
test ! -d "$prefix/bin"
mkdir -p "$prefix/share/licenses/libvpx" "$prefix/lib/cmake/vpx"
cp "$src/LICENSE" "$src/PATENTS" "$src/AUTHORS" "$prefix/share/licenses/libvpx/"
cp "$toolchain/libvpx.lock.json" "$toolchain/libvpx-1.17.0-orbis.patch" "$prefix/share/"
cp "$out/build/vpx_config.h" "$prefix/share/libvpx-config.h"
printf '%s\n' "$mode" >"$prefix/share/libvpx-profile"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$prefix/lib/pkgconfig/vpx.pc"
cp "$toolchain/vpx-config.cmake" "$prefix/lib/cmake/vpx/"
cat >"$out/vpx-version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/vpx/vpx-config-version.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/vpx-version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
if [ "$mode" != debug ]; then
 strings "$prefix/lib/libvpx.a" >"$out/strings.txt"
 if grep -F "$out" "$out/strings.txt"; then echo "Chemin de build libvpx Release" >&2; exit 1; fi
fi
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libvpx-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libvpx-artifacts.sha256
)
