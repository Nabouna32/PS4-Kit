#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contrôle structurel du module de référence, sans modifier les binaires."""
import argparse
import struct
from pathlib import Path

ELF_HEADER = struct.Struct("<16sHHIQQQIHHHHHH")
PROGRAM_HEADER = struct.Struct("<IIQQQQQQ")
PT_LOAD = 1
PT_GNU_RELRO = 0x6474E552
PT_SCE_RELRO = 0x61000010


def check(data: bytes, native: bool) -> list[str]:
    if len(data) < ELF_HEADER.size:
        return ["En-tête ELF tronqué"]
    ident, etype, machine, _, _, offset, _, _, _, entsize, count, *_ = ELF_HEADER.unpack_from(data)
    if ident[:7] != b"\x7fELF\x02\x01\x01" or machine != 62:
        return ["ELF64 x86-64 little-endian attendu"]
    if etype != (0xFE18 if native else 3):
        return ["Type ELF inattendu pour le module"]
    if entsize != PROGRAM_HEADER.size or count == 0 or offset < ELF_HEADER.size:
        return ["Table des segments invalide"]
    if offset + count * entsize > len(data):
        return ["Table des segments tronquée"]
    errors = []
    loads = []
    relro_count = 0
    relro_type = PT_SCE_RELRO if native else PT_GNU_RELRO
    for i in range(count):
        kind, flags, fileoff, addr, _, filesz, memsz, align = PROGRAM_HEADER.unpack_from(
            data, offset + i * entsize)
        if kind == relro_type:
            relro_count += 1
        if kind != PT_LOAD:
            continue
        if filesz > memsz or fileoff + filesz > len(data):
            errors.append(f"PT_LOAD {i}: taille hors limites")
        if flags & 3 == 3:
            errors.append(f"PT_LOAD {i}: écriture et exécution simultanées")
        if align > 1 and (align & (align - 1) or fileoff % align != addr % align):
            errors.append(f"PT_LOAD {i}: alignement incohérent")
        if memsz:
            for prev, start, end in loads:
                if max(addr, start) < min(addr + memsz, end):
                    errors.append(f"PT_LOAD {prev} et {i}: plages virtuelles superposées")
            loads.append((i, addr, addr + memsz))
    if not loads:
        errors.append("Aucun PT_LOAD non vide")
    # Le convertisseur OpenOrbis épinglé traite un seul intervalle RELRO.
    # Ce contrôle est propre à ce contrat, pas une règle universelle ELF.
    if relro_count != 1:
        errors.append(f"Contrat du convertisseur : un RELRO attendu, {relro_count} trouvé(s)")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--native", action="store_true")
    args = parser.parse_args()
    errors = check(args.file.read_bytes(), args.native)
    for error in errors:
        print("FAIL:", error)
    if not errors:
        print("PASS: structure des segments (pas une validation matérielle)")
    return int(bool(errors))


if __name__ == "__main__":
    raise SystemExit(main())
