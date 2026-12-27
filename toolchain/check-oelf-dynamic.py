#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifie uniquement la cohérence des métadonnées ELF64 de la table dynamique."""
from pathlib import Path
import struct
import sys


def check(path):
    data = path.read_bytes()
    if data[:6] != b"\x7fELF\x02\x01":
        raise ValueError("ELF64 little-endian attendu")
    _, _, _, _, _, phoff, shoff, _, ehsize, phentsize, phnum, shentsize, shnum, _ = struct.unpack_from(
        "<16sHHIQQQIHHHHHH", data)
    if ehsize != 64 or phentsize != 56 or shentsize != 64 or not phnum or not shnum:
        raise ValueError("Tailles/nombres de tables ELF inattendus")
    if phoff + phentsize * phnum > len(data) or shoff + shentsize * shnum > len(data):
        raise ValueError("Table hors fichier")
    segments = [struct.unpack_from("<IIQQQQQQ", data, phoff + i * phentsize) for i in range(phnum)]
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, shoff + i * shentsize) for i in range(shnum)]
    dynamic_segments = [p for p in segments if p[0] == 2]
    dynamic_sections = [(i, s) for i, s in enumerate(sections) if s[1] == 6]
    if len(dynamic_segments) != 1 or len(dynamic_sections) != 1:
        raise ValueError("PT_DYNAMIC et SHT_DYNAMIC uniques requis")
    p, (index, s) = dynamic_segments[0], dynamic_sections[0]
    segment = (p[2], p[3], p[5])
    section = (s[4], s[3], s[5])
    if segment != section:
        raise ValueError(f"SHT_DYNAMIC index {index} {section} != PT_DYNAMIC {segment}")
    if p[2] + p[5] > len(data):
        raise ValueError("Table dynamique hors fichier")
    print(f"SHT_DYNAMIC index {index}/{shnum} = PT_DYNAMIC : offset {p[2]:#x}, taille {p[5]:#x}")


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise ValueError("Usage : check-oelf-dynamic.py ELF")
        check(Path(sys.argv[1]))
    except (OSError, ValueError, struct.error) as error:
        sys.exit(str(error))
