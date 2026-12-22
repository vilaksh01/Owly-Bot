# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Joins the Claude Code pictures in docs/images into docs/images/demo.gif: real captures of the Agents screens, at twice
their size, with a line under each. It needs no device, only Pillow:  pip install pillow

    python firmware/tools/make_demo_gif.py
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
IMAGES = os.path.join(HERE, "..", "..", "docs", "images")
OUT = os.environ.get("OWLY_GIF") or os.path.join(IMAGES, "demo.gif")

# Each picture, the line under it, and how long it stays, in the order the tour goes.
TOUR = [
    ("claude-now", "Every session in one list", 2.4),
    ("claude-chain", "The steps it took, newest first", 2.4),
    ("claude-files", "Every file it changed", 2.4),
    ("claude-commits", "And the commits", 2.0),
    ("claude-actions", "Stop it, steer it, ask for a recap", 2.4),
    ("claude-steer", "Send a message, or type your own", 2.4),
    ("claude-ask", "Approve a request with all of it shown", 2.6),
    ("claude-question", "Answer its questions", 2.2),
    ("claude-limits", "Limits for each account", 2.4),
    ("claude-keys", "Shortcuts that fit the app in front", 2.4),
]


def font(size):
    for path in ("/System/Library/Fonts/Helvetica.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                 "C:/Windows/Fonts/segoeui.ttf"):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def main():
    frames, times = [], []
    for name, caption, seconds in TOUR:
        path = os.path.join(IMAGES, name + ".png")
        if not os.path.exists(path):
            sys.exit(f"missing {os.path.relpath(path)}")
        screen = Image.open(path).convert("RGB").resize((640, 480), Image.NEAREST)
        sheet = Image.new("RGB", (640, 540), (11, 11, 13))
        sheet.paste(screen, (0, 0))
        draw = ImageDraw.Draw(sheet)
        f = font(24)
        width = draw.textlength(caption, font=f)
        draw.text(((640 - width) / 2, 492), caption, fill=(245, 243, 238), font=f)
        frames.append(sheet.quantize(colors=96, method=Image.MEDIANCUT, dither=Image.NONE))
        times.append(int(seconds * 1000))
    frames[0].save(OUT, save_all=True, append_images=frames[1:], duration=times, loop=0, optimize=True)
    print("wrote", os.path.relpath(OUT), f"({os.path.getsize(OUT) // 1024} KB)")


if __name__ == "__main__":
    main()
