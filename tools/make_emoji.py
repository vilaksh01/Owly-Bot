#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Packs emoji pictures into firmware/assets/emoji.bin, which the firmware carries inside itself.

    python3 tools/make_emoji.py DIR

DIR holds Noto Emoji pictures named emoji_uXXXX.png or just XXXX.png (https://github.com/googlefonts/noto-emoji,
2D/png/128; the pictures are licensed under Apache 2.0). Every picture is made 20 by 20 pixels. The file is:
"EMJ1", the count and the size (u16 each), the code points (u32 each, ascending), then one block per
picture: size*size RGB565 (little endian) followed by size*size alpha bytes, LVGL's RGB565A8.
"""

import re
import struct
import sys
from pathlib import Path

from PIL import Image

SIZE = 20
OUT = Path(__file__).resolve().parent.parent / "firmware/assets/emoji.bin"


def pictures(folder):
    """{code point: its picture}, in order."""
    named = ((re.fullmatch(r"(?:emoji_u)?([0-9a-f]{4,6})(?:_fe0f)?", path.stem), path) for path in folder.glob("*.png"))
    return dict(sorted((int(match[1], 16), path) for match, path in named if match))


def rgb565a8(path):
    image = Image.open(path).convert("RGBA").resize((SIZE, SIZE), Image.LANCZOS)
    rgba = image.tobytes()
    pixels = zip(rgba[0::4], rgba[1::4], rgba[2::4])
    return b"".join(struct.pack("<H", r >> 3 << 11 | g >> 2 << 5 | b >> 3) for r, g, b in pixels) + rgba[3::4]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    found = pictures(Path(sys.argv[1]))
    if not found:
        sys.exit("no pictures found")
    head = b"EMJ1" + struct.pack(f"<HH{len(found)}I", len(found), SIZE, *found)
    out = head + b"".join(rgb565a8(path) for path in found.values())
    OUT.write_bytes(out)
    print(f"{len(found)} emoji, {len(out)} bytes -> {OUT}")


if __name__ == "__main__":
    main()
