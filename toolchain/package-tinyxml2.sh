#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test -s "$prefix/lib/libtinyxml2.a"
mkdir -p "$prefix/share/licenses/tinyxml2"
cp "$out/tinyxml2-9148bdf719e997d1f474be6bcc7943881046dba1/LICENSE.txt" "$prefix/share/licenses/tinyxml2/"
cp "$toolchain/tinyxml2.lock.json" "$toolchain/tinyxml2-11.0.0-security-review.patch" "$prefix/share/"
printf '%s\n' "$mode" >"$prefix/share/tinyxml2-profile"
printf '%s\n' 'TinyXML2 11.0.0 static C++17/PIC plus upstream product security-review backport a737ecb; no external resource loader.' >"$prefix/share/tinyxml2-build-contract"
pc="$prefix/lib/pkgconfig/tinyxml2.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/^Cflags:.*/& -D_FILE_OFFSET_BITS=64/' "$pc"
if [ "$mode" = debug ]; then sed -i 's/^Cflags:.*/& -DTINYXML2_DEBUG/' "$pc"; fi
cp "$toolchain/tinyxml2-profile.cmake" "$prefix/lib/cmake/tinyxml2/"
cp "$out/tinyxml2-9148bdf719e997d1f474be6bcc7943881046dba1/cmake/tinyxml2-config.cmake" "$prefix/lib/cmake/tinyxml2/tinyxml2-config.cmake"
config="$prefix/lib/cmake/tinyxml2/tinyxml2-config.cmake"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/tinyxml2-profile.cmake")' "$config"
cat >>"$config" <<'CMAKE'

if(TARGET tinyxml2::tinyxml2)
  set(${CMAKE_FIND_PACKAGE_NAME}_FOUND TRUE)
endif()
CMAKE
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/tinyxml2-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/tinyxml2-artifacts.sha256)
