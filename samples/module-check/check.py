#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Read the native tables of our own OpenOrbis laboratory modules."""
import base64
import hashlib
from pathlib import Path
import struct
import sys


def nid(name):
    # OpenOrbis create-fself, OELFGenDynlibData.go (calculateNID).
    suffix = bytes.fromhex("518D64A635DED8C1E6B039B1C3E55230")
    digest = hashlib.sha1(name.encode("ascii") + suffix).digest()
    return base64.b64encode(digest[:8][::-1], b"+-").rstrip(b"=") + b"#A#A"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(data, exports):
    def block(start, size):
        require(start + size <= len(data), "truncated segment")
        return data[start:start + size]

    phoff, = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    require(size == 56 and data[16:18] == b"\x18\xfe", "expected native module")
    ph = list(struct.iter_unpack("<IIQQQQQQ", block(phoff, count * size)))
    rx, rw = [p for p in ph if p[0] == 1]
    relro, = [p for p in ph if p[0] == 0x61000010]
    param, = [p for p in ph if p[0] == 0x61000002]
    dyn, = [p for p in ph if p[0] == 2]
    native, = [p for p in ph if p[0] == 0x61000000]
    require((rx[1], relro[1], rw[1]) == (5, 4, 6), "unexpected permissions")
    for left, right in ((rx, relro), (relro, rw)):
        require(left[3] + left[6] == right[3] and left[2] + left[5] == right[2]
                and right[3] % 16384 == 0, "non-contiguous mapping")
    require(param[2:4] == rw[2:4] and rw[5] >= 24 and param[5:7] == (24, 24)
            and block(param[2], 24) == struct.pack("<QQQ", 24, 0x13C13F4BF, 0x1000051),
            "invalid module parameter")
    entries = list(struct.iter_unpack("<QQ", block(dyn[2], dyn[5])))
    tags = dict(entries)
    require(len(entries) == len(tags) and entries[-1] == (0, 0), "ambiguous dynamic tags")
    require(tags[0x61000031] == tags[0x6100002D] == 0, "unexpected relocations")
    require(tags[0x6100003B] == 24, "symbol size")

    def table(offset, length):
        require(tags[offset] + tags[length] <= native[5], "table overflow")
        return block(native[2] + tags[offset], tags[length])

    strings = table(0x61000035, 0x61000037)
    symbols = table(0x61000039, 0x6100003F)

    def string(index):
        return strings[index:strings.index(0, index)]

    require(string(tags[1]) == b"libkernel.prx", "dependency")
    functions = set()
    for index, info, _, section, address, length in struct.iter_unpack("<IBBHQQ", symbols):
        name = string(index)
        if not section:
            require(not name or (info == 32 and name in (b"module_start", b"module_stop")),
                    "unexpected import")
        elif info == 18:
            require(rx[3] <= address < address + length <= rx[3] + rx[5], "function outside RX")
            functions.add(name)
    require(functions == {nid(s) for s in ["_init", "_fini", *exports]}, "export mismatch")


if __name__ == "__main__":
    check(Path(sys.argv[1]).read_bytes(), sys.argv[2:])
    print("PASS: module parameter, mappings, libkernel, no relocations, exports:", *sys.argv[2:])
