#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
prefix=$(cd "$(dirname "$0")/.." && pwd)
[ "$#" -gt 0 ] || exit 2
for option in "$@"; do
    case "$option" in
      --version) echo 2.3.2;;
      --prefix) echo "$prefix";;
      --cflags) printf '%s\n' "-I$prefix/include -I$prefix/include/taglib -DTAGLIB_STATIC";;
      --libs)
        zlib=$(realpath -e "${TAGLIB_ZLIB_ROOT:?TAGLIB_ZLIB_ROOT explicite requis}")
        {
            printf 'version 1.4\n'
            (cd "$zlib"; sha256sum lib/libz.a include/zlib.h include/zconf.h)
        } | cmp - "$prefix/share/taglib-zlib.identity"
        printf '%s\n' "-L$prefix/lib -ltag $zlib/lib/libz.a"
        ;;
      *) echo "Option TagLib inconnue : $option" >&2; exit 2;;
    esac
done
