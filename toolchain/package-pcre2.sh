#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for lib in 8 16 32 posix; do test -s "$prefix/lib/libpcre2-$lib.a"; done
grep -Fx 'PCRE2_SUPPORT_JIT:STRING=OFF' "$out/build/CMakeCache.txt"
grep -Fx 'PCRE2_SUPPORT_UNICODE:BOOL=ON' "$out/build/CMakeCache.txt"
mkdir -p "$prefix/share/licenses/pcre2"
cp "$out/pcre2-10.50/LICENCE.md" "$out/pcre2-10.50/cmake/COPYING-CMAKE-SCRIPTS" "$prefix/share/licenses/pcre2/"
cp "$toolchain/pcre2.lock.json" "$prefix/share/"
printf '%s\n' "$mode" >"$prefix/share/pcre2-profile"
printf '%s\n' 'PCRE2 10.50 static PIC 8/16/32-bit UTF Unicode and POSIX, interpreter only (JIT/fuzz/CLI off).' >"$prefix/share/pcre2-build-contract"
for pc in "$prefix"/lib/pkgconfig/libpcre2-*.pc; do
    sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
done
config="$prefix/bin/pcre2-config"
python3 -B - "$config" <<'PYTHON'
import re, sys
from pathlib import Path
p = Path(sys.argv[1])
s = p.read_text()
s, n = re.subn(r'^prefix=.*$', 'prefix=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P) || exit 1', s, count=1, flags=re.M)
assert n == 1
# Pas de recherche runtime de bibliothèque dans le profil statique.
s, n = re.subn(r'^libR=\ncase .*?^esac$', 'libR=', s, count=1, flags=re.M | re.S)
assert n == 1
p.write_text(s)
PYTHON
cp "$toolchain/pcre2-profile.cmake" "$prefix/lib/cmake/pcre2/"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/pcre2-profile.cmake")' "$prefix/lib/cmake/pcre2/pcre2-config.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" "$prefix/bin" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/pcre2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/pcre2-artifacts.sha256)
