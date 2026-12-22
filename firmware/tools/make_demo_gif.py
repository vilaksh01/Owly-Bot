# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Joins the frames that screenshots.py saved into docs/images/demo.gif: the real screen of a real Owly, at twice its
size, with a line under each frame. Needs Pillow:  pip install pillow
"""
import glob
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FRAMES = os.environ.get("OWLY_FRAMES") or os.path.join(HERE, "..", "..", "docs", "images", "frames")
OUT = os.path.join(HERE, "..", "..", "docs", "images", "demo.gif")
CAPTIONS = {"1-working": "An agent is working", "2-needs-you": "It needs you", "3-approved": "You approve on Owly",
            "4-done": "It carries on, then finishes", "5-agents": "Every session, at a glance"}
SECONDS = {"1-working": 2.2, "2-needs-you": 2.6, "3-approved": 2.0, "4-done": 2.0, "5-agents": 2.4}


def font(size):
    for path in ("/System/Library/Fonts/Helvetica.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                 "C:/Windows/Fonts/segoeui.ttf"):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def main():
    names = sorted(glob.glob(os.path.join(FRAMES, "*.ppm")))
    if not names:
        sys.exit("no frames: run screenshots.py first")
    frames, times = [], []
    for name in names:
        key = os.path.splitext(os.path.basename(name))[0]
        screen = Image.open(name).convert("RGB").resize((640, 480), Image.NEAREST)
        sheet = Image.new("RGB", (640, 540), (11, 11, 13))
        sheet.paste(screen, (0, 0))
        draw = ImageDraw.Draw(sheet)
        text = CAPTIONS.get(key, key)
        f = font(24)
        width = draw.textlength(text, font=f)
        draw.text(((640 - width) / 2, 492), text, fill=(245, 243, 238), font=f)
        frames.append(sheet.quantize(colors=96, method=Image.MEDIANCUT, dither=Image.NONE))
        times.append(int(SECONDS.get(key, 2.0) * 1000))
    frames[0].save(OUT, save_all=True, append_images=frames[1:], duration=times, loop=0, optimize=True)
    print("wrote", os.path.relpath(OUT), f"({os.path.getsize(OUT) // 1024} KB)")


if __name__ == "__main__":
    main()
