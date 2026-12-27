#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Identité de tous les headers FT, normalisant uniquement l'activation HarfBuzz."""
import hashlib
from pathlib import Path
import sys

root=Path(sys.argv[1]).resolve(strict=True)
option=Path("freetype/config/ftoption.h")
hashes=[]
for f in sorted(root.rglob("*")):
    if f.is_symlink():
        raise ValueError("En-tête FT redirigé")
    if not f.is_file():
        continue
    rel=f.relative_to(root)
    data=f.read_bytes()
    if rel==option:
        enabled=b"#define FT_CONFIG_OPTION_USE_HARFBUZZ\n"
        disabled=b"/* #define FT_CONFIG_OPTION_USE_HARFBUZZ */\n"
        if data.count(enabled)+data.count(disabled)!=1:
            raise ValueError("Option HarfBuzz ambiguë")
        data=data.replace(enabled,disabled)
    hashes.append(f"{hashlib.sha256(data).hexdigest()}  {rel.as_posix()}")
if not hashes or not (root/option).is_file():
    raise ValueError("En-têtes FT absents")
print(hashlib.sha256(("\n".join(hashes)+"\n").encode()).hexdigest())
