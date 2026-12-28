#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
if grep -E '^#define HAVE_(AIX|DARWIN|FREEBSD|LINUX|NETBSD|SOLARIS|WIN32|OS2)_CDROM ' "$out/build/config.h"; then
    echo "Pilote physique inattendu" >&2; exit 1
fi
grep -Fx '#define HAVE_ROCK 1' "$out/build/config.h"
grep -Fx '#define HAVE_JOLIET 1' "$out/build/config.h"
mkdir -p "$prefix/share/licenses/libcdio" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/CDIO"
cp "$out/libcdio-2.4.0/COPYING" "$prefix/share/licenses/libcdio/"
cp "$toolchain/libcdio.lock.json" "$toolchain/libcdio-2.4.0-image-only.patch" "$toolchain/libcdio-2.4.0-stat-ownership.patch" "$prefix/share/"
cp "$toolchain/CDIOConfig.cmake" "$toolchain/CDIOConfigVersion.cmake" "$prefix/lib/cmake/CDIO/"
printf '%s\n' "$mode" >"$prefix/share/libcdio-profile"
python3 - "$out/libcdio-2.4.0" "$prefix/share/licenses/libcdio" <<'PY'
from pathlib import Path
import re,sys
src,out=map(Path,sys.argv[1:])
for p in (src/'lib/udf/udf_fs.c',src/'lib/driver/netbsd.c'):
    notice=re.match(r'(?:/\*.*?\*/\s*)+',p.read_text(),re.S)
    if notice is None or 'Redistribution and use in source and binary forms' not in notice.group():
        raise SystemExit(f"Notice BSD absente : {p.name}")
    (out/(p.name+'.notice')).write_text(notice.group())
PY
for name in libcdio libcdio++ libiso9660 libiso9660++ libudf; do
    test -s "$prefix/lib/$name.a"
    if test -f "$prefix/lib/$name.la"; then rm -- "$prefix/lib/$name.la"; fi
    pc="$prefix/lib/pkgconfig/$name.pc"
    grep -Fx 'Version: 2.4.0' "$out/build/$name.pc"
    cat >"$pc" <<PC
prefix=@{pcfiledir}/../..
libdir=@{prefix}/lib
includedir=@{prefix}/include
Name: $name
Description: GNU CDIO image-only static library
Version: 2.4.0
Libs: -L@{libdir} -l$(cut -c4- <<< "$name")
Cflags: -I@{includedir}
PC
    sed -i 's/@{/$\{/g' "$pc"
    case "$name" in
      libcdio) echo 'Libs.private: -lm' >>"$pc";;
      libcdio++|libiso9660|libudf) echo 'Requires.private: libcdio = 2.4.0' >>"$pc";;
      libiso9660++) echo 'Requires.private: libcdio++ = 2.4.0, libiso9660 = 2.4.0' >>"$pc";;
    esac
done
# Aucun outil, aucun lien symbolique et aucune bibliothèque dynamique.
(cd "$prefix"; test ! -d bin
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libcdio-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libcdio-artifacts.sha256)
