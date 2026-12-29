#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test -s "$prefix/lib/libtinyxml.a"
expected=$'tinystr.cpp\ntinyxml.cpp\ntinyxmlerror.cpp\ntinyxmlparser.cpp'
actual=$(llvm-ar-${llvm_major} t "$prefix/lib/libtinyxml.a" | sed -E 's/[.](o|obj)$//' | sort)
test "$actual" = "$expected"
mkdir -p "$prefix/share/licenses/tinyxml" "$prefix/lib/cmake/tinyxml" "$prefix/lib/pkgconfig"
src="$out/tinyxml-2.6.2_2"
cp "$src/README" "$prefix/share/licenses/tinyxml/"
sed -n '1,/^\*\//p' "$src/include/tinyxml.h" >"$prefix/share/licenses/tinyxml/LICENSE"
grep -Fq 'This notice may not be removed' "$prefix/share/licenses/tinyxml/LICENSE"
cp "$toolchain/tinyxml.lock.json" "$prefix/share/"
cp "$toolchain/tinyxml-config.cmake" "$toolchain/tinyxml-config-version.cmake" "$prefix/lib/cmake/tinyxml/"
printf '%s\n' "$mode" >"$prefix/share/tinyxml-profile"
printf '%s\n' 'TinyXML 2.6.2 legacy STL repack 2.6.2_2, four unmodified source units, C++17 PIC. Legacy compatibility only, use TinyXML2 for new applications.' >"$prefix/share/tinyxml-build-contract"
cat >"$prefix/lib/pkgconfig/tinyxml.pc" <<'PC'
prefix=${pcfiledir}/../..
exec_prefix=${prefix}
libdir=${prefix}/lib
includedir=${prefix}/include

Name: tinyxml
Description: TinyXML 2.6.2 historical STL API
Version: 2.6.2
Libs: -L${libdir} -ltinyxml
Cflags: -I${includedir}
PC
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/tinyxml-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/tinyxml-artifacts.sha256)
