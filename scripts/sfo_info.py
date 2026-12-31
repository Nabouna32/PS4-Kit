#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inspection locale des métadonnées PSF ordinaires, strictement en lecture seule.

Format de référence : OpenOrbis/LibOrbisPkg, ParamSfo.cs @ 92a4e7f.
Implémentation indépendante ; aucun format enveloppé, PKG/PFS, clé ou signature.
"""
import argparse
import json
import os
from pathlib import Path
import re
import stat
import struct

MAX_BYTES = 1024 * 1024
MAX_FIELDS = 1024
HEADER = struct.Struct("<4sIIII")
ENTRY = struct.Struct("<HHIII")


def nonoverlap(spans, label):
    end = 0
    for start, stop in sorted(spans):
        if start < end:
            raise ValueError(f"{label} chevauchants")
        end = stop


def inspect_sfo(data):
    if not HEADER.size <= len(data) <= MAX_BYTES:
        raise ValueError("Taille de métadonnées hors limite")
    magic, version, key_start, value_start, count = HEADER.unpack_from(data)
    if magic != b"\x00PSF":
        raise ValueError("Seul le PSF ordinaire non enveloppé est accepté")
    if version != 0x101:
        raise ValueError(f"Version PSF non qualifiée : {version:#x}")
    if count > MAX_FIELDS:
        raise ValueError("Nombre de champs hors limite")
    table_end = HEADER.size + count * ENTRY.size
    if not table_end <= key_start <= value_start <= len(data) or value_start % 4:
        raise ValueError("Tables PSF hors limites ou non alignées")
    fields, key_spans, value_spans = {}, [], []
    for index in range(count):
        ko, fmt, length, capacity, offset = ENTRY.unpack_from(data, HEADER.size + index * ENTRY.size)
        key_pos = key_start + ko
        if key_pos >= value_start:
            raise ValueError("Clé hors de sa table")
        key_end = data.find(b"\x00", key_pos, value_start)
        if key_end < 0:
            raise ValueError("Clé non terminée")
        name = data[key_pos:key_end].decode("ascii")
        if not re.fullmatch(r"[A-Z0-9_]{1,63}", name) or name in fields:
            raise ValueError("Nom de champ invalide ou dupliqué")
        key_spans.append((key_pos, key_end + 1))
        value_pos = value_start + offset
        if not 0 < length <= capacity or value_pos + capacity > len(data):
            raise ValueError(f"Valeur PSF hors limites : {name}")
        value_spans.append((value_pos, value_pos + capacity))
        raw = data[value_pos:value_pos + length]
        if fmt == 0x0204:
            if raw[-1:] != b"\x00" or b"\x00" in raw[:-1]:
                raise ValueError(f"Texte PSF non terminé ou nul incorporé : {name}")
            value = raw[:-1].decode("utf-8")
            kind = "utf8"
        elif fmt == 0x0404:
            if length != 4 or capacity != 4:
                raise ValueError(f"Entier PSF mal dimensionné : {name}")
            value = struct.unpack("<I", raw)[0]
            kind = "uint32"
        else:
            raise ValueError(f"Type PSF non qualifié : {name}")
        fields[name] = {"type": kind, "value": value, "capacity": capacity}
    nonoverlap(key_spans, "Noms de champs")
    nonoverlap(value_spans, "Valeurs de champs")
    return {"schema_version": 1, "format": "PSF", "format_version": "1.01", "fields": fields}


def read_plain(path):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as stream:
        st = os.fstat(stream.fileno())
        if not stat.S_ISREG(st.st_mode) or st.st_size > MAX_BYTES:
            raise ValueError("Fichier PSF ordinaire attendu (1 Mio maximum)")
        data = stream.read(MAX_BYTES + 1)
        if len(data) != st.st_size:
            raise ValueError("Métadonnées modifiées pendant la lecture")
        return inspect_sfo(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sfo", type=Path, help="Fichier PSF ordinaire déjà accessible")
    args = parser.parse_args()
    try:
        result = read_plain(args.sfo)
    except (OSError, ValueError, UnicodeError) as error:
        parser.exit(1, f"Inspection SFO refusée : {error}\n")
    print(json.dumps(result, ensure_ascii=False, sort_keys=True, indent=2))


if __name__ == "__main__":
    main()
