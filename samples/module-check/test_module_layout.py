# SPDX-License-Identifier: MIT
import unittest
from check_module_layout import *


def image(headers, native=False):
    data = bytearray(0x5000)
    ident = b"\x7fELF\x02\x01\x01" + bytes(9)
    ELF_HEADER.pack_into(data, 0, ident, 0xFE18 if native else 3, 62, 1, 0, 64, 0, 0, 64, 56, len(headers), 0, 0, 0)
    for i, header in enumerate(headers):
        PROGRAM_HEADER.pack_into(data, 64 + 56 * i, *header)
    return bytes(data)


rx = (PT_LOAD, 5, 0x1000, 0x1000, 0, 0x100, 0x100, 0x1000)
rw = (PT_LOAD, 6, 0x2000, 0x2000, 0, 0x100, 0x100, 0x1000)
relro = (PT_GNU_RELRO, 4, 0x2000, 0x2000, 0, 0x100, 0x100, 1)
native_relro = (PT_SCE_RELRO, *relro[1:])


class LayoutTest(unittest.TestCase):
    def test_valid(self):
        self.assertEqual(check(image([rx, rw, relro]), False), [])
        self.assertEqual(check(image([rx, rw, native_relro], True), True), [])

    def test_duplicate(self):
        self.assertTrue(any("superposées" in e for e in check(image([rx, rw, rw, native_relro], True), True)))

    def test_two_relro(self):
        self.assertTrue(any("2 trouvé" in e for e in check(image([rx, rw, relro, relro]), False)))

    def test_invalid(self):
        self.assertTrue(check(b"", False))
        self.assertTrue(check(image([rx, rw, native_relro], True), False))

    def test_wx(self):
        wx = (PT_LOAD, 7, *rw[2:])
        self.assertTrue(any("simultanées" in e for e in check(image([rx, wx, relro]), False)))

    def test_alignment(self):
        bad = (PT_LOAD, 6, 0x2010, 0x2000, 0, 0x100, 0x100, 0x1000)
        self.assertTrue(any("alignement" in e for e in check(image([rx, bad, relro]), False)))


if __name__ == "__main__":
    unittest.main()
