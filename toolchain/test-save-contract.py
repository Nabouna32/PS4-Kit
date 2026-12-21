# SPDX-License-Identifier: MIT
import unittest


class Transaction:
    def __init__(self, store, owner, quota):
        self.store = store
        self.owner = owner
        self.quota = quota
        self.closed = False
        self.pending = None

    def check(self, user):
        if self.closed:
            raise RuntimeError("closed")
        if user != self.owner:
            self.close()
            raise PermissionError("user changed")

    def stage(self, user, payload):
        self.check(user)
        if len(payload) > self.quota:
            self.close()
            raise OverflowError("quota exceeded")
        self.pending = bytes(payload)

    def commit(self, user):
        self.check(user)
        try:
            if self.pending is None:
                raise RuntimeError("empty transaction")
            self.store[self.owner] = self.pending
        finally:
            self.close()

    def close(self):
        self.pending = None
        self.closed = True


class SaveTest(unittest.TestCase):
    def setUp(self):
        self.store = {1: b"old", 2: b"two"}
        self.tx = Transaction(self.store, 1, 4)

    def assert_aborted(self):
        self.assertEqual(self.store, {1: b"old", 2: b"two"})
        self.assertIsNone(self.tx.pending)
        with self.assertRaises(RuntimeError):
            self.tx.commit(1)

    def test_interruption(self):
        self.tx.stage(1, b"next")
        self.tx.close()
        self.tx.close()
        self.assert_aborted()

    def test_quota(self):
        self.tx.stage(1, b"next")
        with self.assertRaises(OverflowError):
            self.tx.stage(1, b"extra")
        self.assert_aborted()

    def test_owner(self):
        with self.assertRaises(PermissionError):
            self.tx.stage(2, b"new")
        self.assert_aborted()

    def test_switch(self):
        self.tx.stage(1, b"next")
        with self.assertRaises(PermissionError):
            self.tx.commit(2)
        self.assert_aborted()

    def test_commit(self):
        data = bytearray(b"next")
        self.tx.stage(1, data)
        data.clear()
        self.tx.commit(1)
        self.assertEqual(self.store, {1: b"next", 2: b"two"})
        with self.assertRaises(RuntimeError):
            self.tx.stage(1, b"")


if __name__ == "__main__":
    unittest.main()
