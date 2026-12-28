#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for lib in libfmt.a libfmt-c.a; do test -s "$prefix/lib/$lib"; done
grep -Fx 'FMT_DEBUG_POSTFIX:STRING=' "$out/build/CMakeCache.txt"
grep -Fx 'FMT_OS:BOOL=ON' "$out/build/CMakeCache.txt"
mkdir -p "$prefix/share/licenses/fmt"
cp "$out/fmt-12.2.1/LICENSE" "$prefix/share/licenses/fmt/"
cp "$toolchain/fmt.lock.json" "$toolchain/fmt-12.2.1-fd.patch" "$prefix/share/"
cp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
printf '%s\n' "$mode" >"$prefix/share/fmt-profile"
printf '%s\n' 'Static C++17 and C binding; OS API enabled, explicit CLOEXEC/NONBLOCK verified on opened fd, no implicit file access.' >"$prefix/share/fmt-build-contract"
pc="$prefix/lib/pkgconfig/fmt.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s|^exec_prefix=.*$|exec_prefix=${prefix}|' "$pc"
cp "$pc" "$prefix/lib/pkgconfig/fmt-c.pc"
sed -i 's/^Name: fmt$/Name: fmt-c/;s/-lfmt$/-lfmt-c/' "$prefix/lib/pkgconfig/fmt-c.pc"
printf '%s\n' 'Requires.private: fmt = 12.2.1' >> "$prefix/lib/pkgconfig/fmt-c.pc"
cp "$toolchain/fmt-profile.cmake" "$prefix/lib/cmake/fmt/"
cp "$out/build/fmt-config.cmake" "$prefix/lib/cmake/fmt/fmt-config.cmake"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/fmt-profile.cmake")' "$prefix/lib/cmake/fmt/fmt-config.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/fmt-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/fmt-artifacts.sha256)
