#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/flatbuffers-variant.sh"
case "$mode" in
 host)
   test -s "$prefix/lib/libflatbuffers.a"
   test "$("$prefix/bin/flatc" --version)" = "flatc version $version"
   grep -Fq -- '-DFLATBUFFERS_LOCALE_INDEPENDENT=1' "$out/build/compile_commands.json"
   locale=1
   libs='-L${libdir} -lflatbuffers';;
 debug|release)
   test ! -e "$prefix/bin/flatc" && test ! -e "$prefix/lib/libflatbuffers.a"
   locale=0
   libs='';;
 *) exit 2;;
esac
mkdir -p "$prefix/share/licenses/flatbuffers" "$prefix/lib/pkgconfig"
cp "$out/$source_directory/LICENSE" "$prefix/share/licenses/flatbuffers/"
cp "$fb_lock" "$prefix/share/flatbuffers.lock.json"
if [ "${PS4_KIT_FLATBUFFERS_VARIANT:-default}" = piers ]; then
    cp "$toolchain/flatbuffers-23.3.3-check-symbol.patch" "$prefix/share/"
fi
cp "$toolchain/flatbuffers-config.cmake" "$prefix/lib/cmake/flatbuffers/"
printf '%s\n' "$mode" >"$prefix/share/flatbuffers-profile"
printf '%s\n' "FlatBuffers $version, C++17 binary header runtime target, matching source-built flatc and parser library host only; exact host root/hash required for cross generation." >"$prefix/share/flatbuffers-build-contract"
for pc in flatbuffers flatbuffers-headers; do
    selected=
    [ "$pc" != flatbuffers ] || selected=$libs
    cat >"$prefix/lib/pkgconfig/$pc.pc" <<PC
prefix=\${pcfiledir}/../..
exec_prefix=\${prefix}
libdir=\${prefix}/lib
includedir=\${prefix}/include

Name: $pc
Description: FlatBuffers exact C++ runtime
Version: $version
Libs: $selected
Cflags: -I\${includedir} -DFLATBUFFERS_LOCALE_INDEPENDENT=$locale
PC
done
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/flatbuffers-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/flatbuffers-artifacts.sha256)
