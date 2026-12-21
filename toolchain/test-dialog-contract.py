# SPDX-License-Identifier: MIT
import unittest


class Dialog:
    def __init__(self):
        self.state = "idle"
        self.focus = "application"
        self.pending = None

    def open(self):
        if self.state != "idle":
            raise RuntimeError("dialog busy")
        self.focus = "dialog"
        self.state = "active"

    def close(self, raw=None):
        if self.state != "active":
            raise RuntimeError("dialog inactive")
        if raw is not None:
            if len(raw) > 16:
                raise ValueError("capacity")
            value = raw.decode("utf-16-le", errors="strict")
            if "\0" in value:
                raise ValueError("embedded null")
            self.pending = value
        self.state = "closing"

    def completed(self):
        if self.state != "closing":
            raise RuntimeError("unexpected completion")
        result, self.pending = self.pending, None
        self.focus = "application"
        self.state = "idle"
        return result


class TestDialog(unittest.TestCase):
    def test_roundtrip(self):
        dialog = Dialog()
        for value in ("", "é日ع😀", "e\u0301", "😀" * 4):
            dialog.open()
            with self.assertRaises(RuntimeError):
                dialog.open()
            dialog.close(value.encode("utf-16-le"))
            self.assertEqual(dialog.focus, "dialog")
            with self.assertRaises(RuntimeError):
                dialog.open()
            self.assertTrue(dialog.completed() == value)
            self.assertIsNone(dialog.pending)
            self.assertEqual(dialog.focus, "application")

    def test_reject_then_cancel(self):
        dialog = Dialog()
        dialog.open()
        for raw in (b"\x00", b"\x00\xd8", b"\x00\xdc", bytes(2), b"ab"*9):
            with self.assertRaises(ValueError):
                dialog.close(raw)
        dialog.close()
        with self.assertRaises(RuntimeError):
            dialog.close()
        self.assertIsNone(dialog.completed())
        self.assertEqual(dialog.focus, "application")
        with self.assertRaises(RuntimeError):
            dialog.completed()


if __name__ == "__main__":
    unittest.main()
