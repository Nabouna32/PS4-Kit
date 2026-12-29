#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
test -s "$prefix/lib/libfribidi.a"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
mkdir -p "$prefix/share/licenses/fribidi" "$prefix/lib/cmake/fribidi"
cp "$out/fribidi-1.0.18/COPYING" "$prefix/share/licenses/fribidi/"
cp "$out/fribidi-1.0.18/gen.tab/unidata/ReadMe.txt" "$prefix/share/licenses/fribidi/Unicode-ReadMe.txt"
cp "$toolchain/fribidi.lock.json" "$toolchain/fribidi-1.0.18-cross.patch" "$prefix/share/"
cp "$toolchain/fribidi-config.cmake" "$toolchain/fribidi-config-version.cmake" "$prefix/lib/cmake/fribidi/"
printf '%s\n' "$mode" > "$prefix/share/fribidi-profile"
# Preuve des entrées réellement compilées, pas seulement du header installé.
ninja -C "$out/build" -t deps > "$out/compiled-dependencies.txt"
for generated in fribidi-unicode-version.h bidi-type.tab.i joining-type.tab.i arabic-shaping.tab.i mirroring.tab.i brackets.tab.i brackets-type.tab.i; do
    grep -E "gen[.]tab/$generated$" "$out/compiled-dependencies.txt" > /dev/null
    test ! -f "$out/fribidi-1.0.18/lib/$generated"
done
grep -Fx '#define FRIBIDI_UNICODE_VERSION "18.0.0"' "$prefix/include/fribidi/fribidi-unicode-version.h"
llvm-strings-${llvm_major} "$prefix/lib/libfribidi.a" > "$out/archive-strings.txt"
grep -Fx '18.0.0' "$out/archive-strings.txt"
if grep -Fx '14.0.0' "$out/archive-strings.txt"; then exit 1; fi
(
 cd "$out/build/gen.tab"
 sha256sum fribidi-unicode-version.h bidi-type.tab.i joining-type.tab.i arabic-shaping.tab.i mirroring.tab.i brackets.tab.i brackets-type.tab.i
) > "$prefix/share/fribidi-unicode-tables.sha256"
(
 cd "$out/fribidi-1.0.18"
 grep -Fx '# BidiTest-18.0.0.txt' test/unicode-conformance/BidiTest.txt >&2
 grep -Fx '# BidiCharacterTest-18.0.0.txt' test/unicode-conformance/BidiCharacterTest.txt >&2
 sha256sum gen.tab/unidata/{ReadMe.txt,UnicodeData.txt,ArabicShaping.txt,BidiMirroring.txt,BidiBrackets.txt} test/unicode-conformance/{BidiTest.txt,BidiCharacterTest.txt}
) > "$prefix/share/fribidi-unicode-source.sha256"
pc="$prefix/lib/pkgconfig/fribidi.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/fribidi-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/fribidi-artifacts.sha256
)
