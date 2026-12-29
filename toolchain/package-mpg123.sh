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
grep -Fx 'PORTABLE_API:BOOL=OFF' "$cache"
grep -Fx 'NETWORK:BOOL=OFF' "$cache"
toolchain=$(cd "$(dirname "$0")" && pwd)
read -r version notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["license_sha256"])' "$toolchain/mpg123.lock.json")"
printf '%s  %s\n' "$notice" "$prefix/share/licenses/mpg123/COPYING" | sha256sum -c -
llvm-ar-${llvm_major} t "$prefix/lib/libmpg123.a" >"$out/package-members.txt"
test -s "$out/package-members.txt"
if grep -Ev '^[a-zA-Z0-9_]+[.]([cSs][.])?(o|obj)$' "$out/package-members.txt"; then exit 1; fi
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/MPG123"
cp "$toolchain/mpg123.lock.json" "$prefix/share/"
printf '%s\n' "$mode" >"$prefix/share/mpg123-profile"
cat >"$prefix/lib/pkgconfig/libmpg123.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libmpg123
Description: MPEG audio decoder
Version: 1.34.1
Libs: -L${libdir} -lmpg123
Libs.private: -lm
Cflags: -I${includedir}
PC
sed -i 's/\\$/$/g' "$prefix/lib/pkgconfig/libmpg123.pc"
cp "$toolchain/MPG123Config.cmake" "$prefix/lib/cmake/MPG123/"
cat >"$out/mpg123-version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/MPG123/MPG123ConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/mpg123-version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test ! -d bin
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/mpg123-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/mpg123-artifacts.sha256
)
