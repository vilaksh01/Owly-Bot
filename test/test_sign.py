# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Sealing an update: with keys made here, never the real one."""

import os
import shutil
import subprocess
import unittest

import support  # noqa: F401
from tools import sign_firmware as sign

PROGRAM = bytes(range(256)) * 40


def new_key():
    return subprocess.run(
        ["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout"], capture_output=True, check=True
    ).stdout


@unittest.skipIf(os.name == "nt" or not shutil.which("openssl"), "needs openssl on a Mac or Linux")
class Seal(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.key = new_key()
        cls.public = sign.public_of(cls.key)
        cls.sealed = sign.seal(PROGRAM, cls.key)

    def test_goes_at_the_end_and_holds(self):
        for _ in range(12):  # signatures differ each time, and some have numbers shorter than 32 bytes
            sealed = sign.seal(PROGRAM, self.key)
            self.assertEqual(sealed[: -sign.SIZE], PROGRAM)
            self.assertTrue(sign.sealed_by(sealed, self.public))

    def test_sealing_twice_leaves_one(self):
        self.assertEqual(sign.program_of(sign.seal(self.sealed, self.key))[0], PROGRAM)

    def test_refuses_no_seal_and_someone_else_s(self):
        self.assertFalse(sign.sealed_by(PROGRAM, self.public))
        self.assertFalse(sign.sealed_by(self.sealed, sign.public_of(new_key())))

    def test_refuses_any_changed_byte(self):
        for at in (0, len(PROGRAM) - 1, len(PROGRAM) + 8, len(self.sealed) - 1):
            with self.subTest(at):
                changed = bytearray(self.sealed)
                changed[at] ^= 1
                self.assertFalse(sign.sealed_by(bytes(changed), self.public))


class Numbers(unittest.TestCase):
    def test_survive_both_ways(self):
        for raw in (b"\0" * 31 + b"\x01" + b"\xff" * 32, b"\x80" + b"\0" * 63):
            der = sign.der_of(raw)
            first, after = sign.number(der, 2)
            self.assertEqual(first + sign.number(der, after)[0], raw)

    def test_the_public_key_in_the_firmware_is_a_whole_one(self):
        self.assertEqual(len(sign.release_key()), 64)


if __name__ == "__main__":
    unittest.main()
