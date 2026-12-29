#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || { echo "Usage : $0 MODE BUILD_OUTPUT ZLIB_PREFIX" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") zlib=$(realpath -e "$3") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$out/zlib-identity"
grep -Fx 'version 1.4' "$out/zlib-identity"
for lib in jpeg turbojpeg; do
 test -s "$prefix/lib/lib$lib.a"
 llvm-ar-${llvm_major} t "$prefix/lib/lib$lib.a" >"$out/$lib-members.txt"
 grep -Eq '^jsimdcpu[.]asm[.](o|obj)$' "$out/$lib-members.txt"
 grep -Eq 'sse2[.]asm[.](o|obj)$' "$out/$lib-members.txt"
 llvm-nm-${llvm_major} --defined-only "$prefix/lib/lib$lib.a" >"$out/$lib-defined.txt"
 if grep -Eq ' [TDB] (inflate.*|deflate.*|crc32.*|adler32.*|zlibVersion|spng_.*)$' "$out/$lib-defined.txt"; then
   echo "Fournisseur générique dupliqué dans lib$lib" >&2; exit 1
 fi
done
grep -Eq ' [TDB] ljt_spng_ctx_new$' "$out/turbojpeg-defined.txt"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libturbojpeg.a" >"$out/turbojpeg-undefined.txt"
grep -Eq ' U inflate$' "$out/turbojpeg-undefined.txt"
grep -Eq ' U deflate$' "$out/turbojpeg-undefined.txt"
mkdir -p "$prefix/share/licenses/libjpeg-turbo"
src="$out/libjpeg-turbo-3.2.2"
cp "$src/LICENSE.md" "$src/README.ijg" "$prefix/share/licenses/libjpeg-turbo/"
cp "$src/src/spng/LICENSE" "$prefix/share/licenses/libjpeg-turbo/libspng-LICENSE"
cp "$src/src/spng/libpng-LICENSE.txt" "$prefix/share/licenses/libjpeg-turbo/"
cp "$toolchain/libjpeg-turbo.lock.json" "$prefix/share/"
cp "$out/zlib-identity" "$prefix/share/libjpeg-turbo-zlib.identity"
cp "$toolchain/libjpeg-turboConfig.cmake" "$prefix/lib/cmake/libjpeg-turbo/"
printf '%s\n' "$mode" >"$prefix/share/libjpeg-turbo-profile"
printf '%s\n' 'libjpeg-turbo 3.2.2 static PIC v6b API/ABI, TurboJPEG and NASM x86_64 runtime dispatch, arithmetic/8/12/16 sample support; private namespaced libspng, exact external zlib1.4, no CLI.' >"$prefix/share/libjpeg-turbo-build-contract"
for pc in "$prefix"/lib/pkgconfig/lib{jpeg,turbojpeg}.pc; do
 sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s|^exec_prefix=.*$|exec_prefix=${prefix}|;s|^libdir=.*$|libdir=${prefix}/lib|;s|^includedir=.*$|includedir=${prefix}/include|;s/^Requires.private: zlib$/Requires.private: zlib = 1.4/;/^Libs[.]private:/d' "$pc"
 printf '%s\n' 'Libs.private: -lm' >>"$pc"
done
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/libjpeg-turbo-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libjpeg-turbo-artifacts.sha256)
