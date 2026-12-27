#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relocaliser curl-config sans perdre les capacités générées par amont."""
from pathlib import Path
import re
import sys

path = Path(sys.argv[1])
text = path.read_text()
text, n = re.subn(r'^prefix=.*$', 'prefix=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)', text,
                   count=1, flags=re.MULTILINE)
if n != 1:
    raise SystemExit("Préfixe curl-config inattendu")
i = text.index("usage()")
text = text[:i] + '''# Le profil statique requiert la fermeture explicite via pkg-config.
static_flags() {
  : "${PKG_CONFIG_LIBDIR:?Fournisseurs pkg-config explicites requis}"
  unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
  export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$PKG_CONFIG_LIBDIR"
  mode=$(cat "$prefix/share/curl-profile") || return 1
  for pair in openssl:openssl zstd:libzstd brotli:libbrotlidec brotli:libbrotlicommon nghttp2:libnghttp2 tls:libidn2 tls:libunistring; do
    name=${pair%%:*}; pc=${pair#*:}
    root=$(CDPATH= cd -- "$(dirname -- "$(pkg-config --path "$pc")")/../.." && pwd) || return 1
    test "$(cat "$root/share/$name-profile")" = "$mode" || return 1
    hash=$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1) || return 1
    grep -Fx "$hash  $name-artifacts.sha256" "$prefix/share/curl-dependencies.sha256" >/dev/null || return 1
  done
  zlib=$(realpath "$(pkg-config --variable=libdir zlib)/libz.a") || return 1
  zheader=$(realpath "$(pkg-config --variable=includedir zlib)/zlib.h") || return 1
  zconfig=$(realpath "$(pkg-config --variable=includedir zlib)/zconf.h") || return 1
  zversion=$(pkg-config --modversion zlib) || return 1
  identity=$(printf 'version %s\\n' "$zversion"; printf '%s  lib/libz.a\\n' "$(sha256sum "$zlib" | cut -d' ' -f1)"; printf '%s  include/zlib.h\\n' "$(sha256sum "$zheader" | cut -d' ' -f1)"; printf '%s  include/zconf.h\\n' "$(sha256sum "$zconfig" | cut -d' ' -f1)") || return 1
  printf '%s\\n' "$identity" | cmp - "$prefix/share/curl-zlib.identity" || return 1
  sslroot=$(CDPATH= cd -- "$(dirname -- "$(pkg-config --path openssl)")/../.." && pwd) || return 1
  cmp "$prefix/share/curl-zlib.identity" "$sslroot/share/openssl-zlib.identity" || return 1
  flags=$(pkg-config --static --libs libcurl) || return 1
  for flag in $flags; do
    case "$flag" in
      -lcurl) printf '%s ' "$prefix/lib/libcurl.a";;
      -lz) printf '%s ' "$zlib";;
      *) printf '%s ' "$flag";;
    esac
  done
  printf '\\n'
}

''' + text[i:]
for option in ("--libs", "--static-libs"):
    pattern = r"^  " + option + r"\)\n[\s\S]*?^    ;;"
    text, n = re.subn(pattern, "  " + option + ")\n    static_flags || exit 1\n    ;;",
                       text, count=1, flags=re.MULTILINE)
    if n != 1:
        raise SystemExit("Option curl-config inattendue: " + option)
path.write_text(text)
