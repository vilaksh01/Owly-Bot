# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Makes docs/images/live-reload.webp: a Lua app being typed, and Owly's screen after each change.

The screens are the real firmware running in the emulator, one recording for each version of the app. Build the emulator
first: python3 firmware/sim/build.py

    python3 -m tools.pictures.live_reload
"""

import difflib
import math
import time
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageDraw

from tools.device import picture_of
from tools.emulator import Emulator
from tools.pictures import IMAGES, MONO, font, save_frames

STEP = 1 / 15

APP = """-- by: you
local t = 0
while true do
  t = t + 0.12
  local y = 120 + math.sin(t) * {bounce}
  owly.cls({back})
  owly.disc(160, y, {size}, {ball})
{eyes}  owly.text(160, 24, "{word}", 0xFFFFFF, 2, true)
  owly.flip()
end"""
EYES = """  owly.disc(142, y - 6, 9, 0x101014)
  owly.disc(178, y - 6, 9, 0x101014)
"""
FIRST = {"bounce": "20", "back": "0x101014", "size": "30", "ball": "0x2BE35A", "eyes": "", "word": "Hello"}
CHANGES = [
    {},
    {"ball": "0xFFA21F"},
    {"size": "48"},
    {"eyes": EYES},
    {"back": "0x4A1D8F", "word": "Hoot!"},
    {"bounce": "44"},
]


def versions():
    now, out = dict(FIRST), []
    for change in CHANGES:
        now.update(change)
        out.append(APP.format(**now))
    return out


def screens(app):
    """What the emulator shows while it runs `app`."""
    with Emulator({"ball.lua": app}) as owly:
        owly.say("app ball.lua")
        time.sleep(1.5)
        return [picture_of(frame) for frame in owly.record(1.6, STEP)]


def same_start(one, other):
    """How many characters two lines have in common before they differ."""
    pairs = enumerate(zip(one, other))
    return next((i for i, (a, b) in pairs if a != b), min(len(one), len(other)))


def typing(old, new):
    """The steps from one version to the next, each with where the caret is: line by line, the way a person would."""
    lines, steps = old.split("\n"), []

    def show(row, column):
        steps.append(("\n".join(lines), len("\n".join(lines[:row])) + (row > 0) + column))

    moved = 0
    for kind, a, b, c, d in difflib.SequenceMatcher(None, old.split("\n"), new.split("\n"), False).get_opcodes():
        if kind == "equal":
            continue
        for k, line in enumerate(new.split("\n")[c:d]):
            row = a + moved + k
            before = lines[row] if k < b - a else None
            if before is None:
                lines.insert(row, "")
                before = ""
            start = same_start(before, line)
            tail = same_start(before[start:][::-1], line[start:][::-1])
            typed, rest = line[start : len(line) - tail], line[len(line) - tail :]
            for n in [*range(0, len(typed), max(1, math.ceil(len(typed) / 12))), len(typed)]:
                lines[row] = line[:start] + typed[:n] + rest
                show(row, start + n)
        moved += (d - c) - (b - a)
    return steps


def picture(code, caret, screen, saved):
    sheet = Image.new("RGB", (1000, 460), (245, 245, 247))
    draw = ImageDraw.Draw(sheet)
    draw.rounded_rectangle((20, 20, 580, 440), 18, (24, 24, 28))
    draw.text((44, 38), "ball.lua", (150, 150, 158), font(14, MONO))
    draw.text((476, 38), "Live", (43, 227, 90) if saved else (150, 150, 158), font(14, MONO))
    draw.ellipse((456, 41, 466, 51), (43, 227, 90) if saved else (90, 90, 98))
    line, column = code[:caret].count("\n"), caret - (code[:caret].rfind("\n") + 1)
    f = font(14, MONO)
    for i, text in enumerate(code.split("\n")):
        y = 72 + i * 25
        if i == line and not saved:
            draw.rectangle((21, y - 4, 579, y + 20), (40, 40, 47))
        colour = (120, 120, 130) if text.startswith("--") else (236, 236, 240)
        draw.text((44, y), text, colour, f)
        if i == line and not saved:
            x = 44 + draw.textlength(text[:column], f)
            draw.rectangle((x, y - 1, x + 2, y + 17), (240, 52, 43))
    draw.rounded_rectangle((608, 72, 980, 388), 34, (32, 32, 36))
    draw.rounded_rectangle((622, 86, 966, 374), 20, (0, 0, 0))
    sheet.paste(screen, (634, 110))
    return sheet


def main():
    apps = versions()
    with ThreadPoolExecutor() as pool:
        shown = list(pool.map(screens, apps))
    frames = []
    for i, app in enumerate(apps):
        if i:  # typing, then the pause after which Live runs it, over the app that is still running
            steps = typing(apps[i - 1], app) + [(app, len(app))] * 4
            running = shown[i - 1]
            frames += [picture(code, caret, running[k % len(running)], False) for k, (code, caret) in enumerate(steps)]
        frames += [picture(app, 0, screen, True) for screen in shown[i]]
    save_frames(frames, IMAGES / "live-reload.webp", STEP, quality=80, method=4)


if __name__ == "__main__":
    main()
