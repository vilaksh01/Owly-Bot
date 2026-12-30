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


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    found = {}
    for f in Path(sys.argv[1]).glob("*.png"):
        m = re.fullmatch(r"(?:emoji_u)?([0-9a-f]{4,6})(?:_fe0f)?", f.stem)
        if m:
            found[int(m.group(1), 16)] = f
    if not found:
        sys.exit("No pictures found.")
    codes = sorted(found)
    out = bytearray(b"EMJ1" + struct.pack("<HH", len(codes), SIZE))
    for c in codes:
        out += struct.pack("<I", c)
    for c in codes:
        im = Image.open(found[c]).convert("RGBA").resize((SIZE, SIZE), Image.LANCZOS)
        px = im.load()
        colour, alpha = bytearray(), bytearray()
        for y in range(SIZE):
            for x in range(SIZE):
                r, g, b, a = px[x, y]
                colour += struct.pack("<H", (r >> 3) << 11 | (g >> 2) << 5 | b >> 3)
                alpha.append(a)
        out += colour + alpha
    target = Path(__file__).resolve().parent.parent / "firmware/assets/emoji.bin"
    target.write_bytes(out)
    print(f"{len(codes)} emoji, {len(out)} bytes -> {target}")


if __name__ == "__main__":
    main()
