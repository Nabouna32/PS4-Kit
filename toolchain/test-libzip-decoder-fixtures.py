#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Générer quatre ZIP originaux minuscules pour le contrat de fenêtres."""
import binascii
import lzma
from pathlib import Path
import struct
import sys

DATA = bytes(i % 19 for i in range(4096))
NAME = b"resource.bin"


def archive(method, payload, flags=0):
    crc = binascii.crc32(DATA)
    size = len(payload)
    local = struct.pack("<I5H3I2H", 0x04034B50, 63, flags, method, 0, 0,
                        crc, size, len(DATA), len(NAME), 0) + NAME + payload
    central = struct.pack("<I6H3I5H2I", 0x02014B50, 63, 63, flags, method, 0, 0,
                          crc, size, len(DATA), len(NAME), 0, 0, 0, 0, 0, 0) + NAME
    end = struct.pack("<I4H2IH", 0x06054B50, 0, 0, 1, 1, len(central), len(local), 0)
    return local + central + end


def lzma_zip(window):
    # ZIP method 14: four-byte wrapper, five properties bytes, stream data.
    # Encode only once with bounded settings, then vary the valid dictionary
    # declaration. The compressed data never needs the larger dictionary.
    encoded = lzma.compress(DATA, format=lzma.FORMAT_ALONE,
                            filters=[{"id": lzma.FILTER_LZMA1, "dict_size": 1 << 20}])
    properties = encoded[:1] + struct.pack("<I", window)
    return archive(14, b"\x09\x14\x05\x00" + properties + encoded[13:], flags=2)


def zstd_zip(window_descriptor):
    # Zstandard frame without content size, a single original raw block,
    # explicit single window descriptor. The block is identical for both.
    frame = b"\x28\xb5\x2f\xfd\x00" + bytes([window_descriptor])
    frame += ((len(DATA) << 3) | 1).to_bytes(3, "little") + DATA
    return archive(93, frame)


def main(root):
    root.mkdir(exist_ok=False)
    (root / "lzma-small.zip").write_bytes(lzma_zip(1 << 20))
    (root / "lzma-large.zip").write_bytes(lzma_zip(1 << 27))
    # Window log = 10 + (descriptor >> 3): 20 and 27.
    (root / "zstd-small.zip").write_bytes(zstd_zip(10 << 3))
    (root / "zstd-large.zip").write_bytes(zstd_zip(17 << 3))


if __name__ == "__main__":
    main(Path(sys.argv[1]))
