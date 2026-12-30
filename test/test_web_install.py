# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The install page's files: every byte lands where the full image has it, and the settings are left alone."""

import struct
import unittest

import support  # noqa: F401
from tools.web_install import manifest, split

SETTINGS = (0x9000, 0x5000)


def image(settings=SETTINGS):
    """A small flash image with a partition table that puts the settings there."""
    full = bytearray(b"\xff" * 0x20000)
    full[0x1000] = full[0x10000] = 0xE9
    full[0x8000:0x8020] = struct.pack("<2sBBII16sI", b"\xaa\x50", 1, 2, *settings, b"nvs", 0)
    full[0xE000:0xE004] = b"\x01\x00\x00\x00"
    full[-1] = 0x42
    return bytes(full)


class Pieces(unittest.TestCase):
    def test_everything_but_the_settings_is_written(self):
        full = image()
        pieces, written = split(full), bytearray(len(full))
        for part in manifest("1.1.0")["builds"][0]["parts"]:
            data = pieces[part["path"]]
            written[part["offset"] : part["offset"] + len(data)] = data
        start, end = SETTINGS[0], sum(SETTINGS)
        self.assertEqual(written[start:end], bytes(SETTINGS[1]), "the settings were written over")
        self.assertEqual(written[0x1000:start], full[0x1000:start])
        self.assertEqual(written[end:], full[end:])

    def test_refuses_an_empty_image(self):
        with self.assertRaises(ValueError):
            split(b"\xff" * 0x20000)

    def test_refuses_settings_under_another_piece(self):
        with self.assertRaises(ValueError):
            split(image((0xD000, 0x2000)))


if __name__ == "__main__":
    unittest.main()
