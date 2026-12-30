# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Joins the Claude Code pictures in docs/images into docs/images/demo.gif: real captures of the Agents screens, at
twice their size, with a line under each. It needs no device.

    python3 -m tools.pictures.demo_gif
"""

from PIL import Image, ImageDraw

from tools.pictures import IMAGES, font, save_frames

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


def frame(name, caption):
    screen = Image.open(IMAGES / f"{name}.png").convert("RGB").resize((640, 480), Image.NEAREST)
    sheet = Image.new("RGB", (640, 540), (11, 11, 13))
    sheet.paste(screen, (0, 0))
    ImageDraw.Draw(sheet).text((320, 492), caption, fill=(245, 243, 238), font=font(24), anchor="ma")
    return sheet.quantize(colors=96, method=Image.MEDIANCUT, dither=Image.NONE)


def main():
    save_frames(
        [frame(name, caption) for name, caption, _ in TOUR],
        IMAGES / "demo.gif",
        [seconds for _, _, seconds in TOUR],
        optimize=True,
    )


if __name__ == "__main__":
    main()
