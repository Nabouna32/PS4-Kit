#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mire DNG CFA originale (aucune image externe), TIFF little-endian 16 bits."""
from pathlib import Path
import struct
import sys

out = Path(sys.argv[1])
if out.exists():
    raise SystemExit("Sortie déjà présente")
width = height = 64
entries = []
def add(tag, kind, value):
    if kind == 2:
        data = value.encode("ascii") + b"\0"
        n = len(data)
    elif kind == 1:
        data = bytes(value)
        n = len(data)
    else:
        fmt = {3: "H", 4: "I", 5: "I", 10: "i"}[kind]
        n = len(value) // (2 if kind in (5, 10) else 1)
        data = struct.pack("<" + fmt * len(value), *value)
    entries.append((tag, kind, n, data))

add(256, 4, [width]); add(257, 4, [height]); add(258, 3, [16])
add(259, 3, [1]); add(262, 3, [32803])
add(271, 2, "PS4 Kit"); add(272, 2, "Synthetic CFA")
add(273, 4, [0]); add(274, 3, [1]); add(277, 3, [1])
add(278, 4, [height]); add(279, 4, [width * height * 2]); add(284, 3, [1])
add(305, 2, "PS4 Kit synthetic")
add(33421, 3, [2, 2]); add(33422, 1, [0, 1, 1, 2])
add(50706, 1, [1, 4, 0, 0]); add(50707, 1, [1, 1, 0, 0])
add(50708, 2, "PS4 Kit Synthetic CFA"); add(50710, 1, [0, 1, 2])
add(50711, 3, [1]); add(50714, 5, [0, 1]); add(50717, 4, [4095])
add(50718, 5, [1, 1, 1, 1]); add(50719, 4, [0, 0])
add(50720, 4, [width, height])
add(50721, 10, [1,1, 0,1, 0,1, 0,1, 1,1, 0,1, 0,1, 0,1, 1,1])
add(50728, 5, [1,1, 1,1, 1,1]); add(50778, 3, [21])
add(50829, 4, [0, 0, height, width])
entries.sort()
offset = 8 + 2 + len(entries) * 12 + 4
values = bytearray()
records = []
for tag, kind, n, data in entries:
    if len(data) <= 4:
        field = data.ljust(4, b"\0")
    else:
        field = struct.pack("<I", offset + len(values))
        values += data
        if len(values) % 2:
            values += b"\0"
    records.append((tag, kind, n, field))
strip = offset + len(values)
ifd = b"".join(struct.pack("<HHI", tag, kind, n) +
               (struct.pack("<I", strip) if tag == 273 else field)
               for tag, kind, n, field in records)
# Motif Bayer RGGB synthétique, niveaux de couleur et variation douce.
samples = [512 + 256 * ((y % 2) * 2 + x % 2) + 8 * (x + y)
           for y in range(height) for x in range(width)]
out.write_bytes(b"II" + struct.pack("<HIH", 42, 8, len(records)) +
                ifd + struct.pack("<I", 0) + values +
                struct.pack("<" + "H" * len(samples), *samples))
