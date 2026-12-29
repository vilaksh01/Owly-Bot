# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Makes docs/images/live-reload.webp: a Lua app being typed, and Owly's screen after each change.

The screens are the real firmware running in the emulator, one recording for each version of the app. Build the emulator
first (python3 firmware/sim/build.py). Needs Pillow:

    python3 firmware/tools/live_reload.py
"""
import difflib
import math
import os
import subprocess
import tempfile
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
SIM = ROOT / "firmware/sim/build/owly-sim"
OUT = ROOT / "docs/images/live-reload.webp"
PORT = 8801  # and the next few, one for each version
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
FIRST = dict(bounce="20", back="0x101014", size="30", ball="0x2BE35A", eyes="", word="Hello")
CHANGES = [dict(), dict(ball="0xFFA21F"), dict(size="48"), dict(eyes=EYES), dict(back="0x4A1D8F", word="Hoot!"),
           dict(bounce="44")]


def versions():
    now, out = dict(FIRST), []
    for change in CHANGES:
        now.update(change)
        out.append(APP.format(**now))
    return out


def screens(card, app, seconds, port):
    """What the emulator shows while it runs `app`."""
    (card / "owly/apps").mkdir(parents=True, exist_ok=True)
    (card / "owly/apps/ball.lua").write_text(app)
    sim = subprocess.Popen([str(SIM)], env={**os.environ, "OWLY_SIM_CARD": str(card), "OWLY_SIM_PORT": str(port)},
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def ask(path, line=None):
        request = urllib.request.Request(f"http://127.0.0.1:{port}{path}", line, {"X-Owly": "1"})
        return urllib.request.urlopen(request, timeout=5).read()

    try:
        time.sleep(5)
        ask("/console", b"touch 39 210")  # Skip, on the welcome screen of a new Owly
        time.sleep(1.5)
        ask("/console", b"app ball.lua")
        time.sleep(1.5)
        out = []
        began = time.time()
        for i in range(int(seconds / STEP)):
            time.sleep(max(0, began + i * STEP - time.time()))
            raw = ask("/frame")[: 320 * 240 * 2]
            out.append(Image.frombytes("RGB", (320, 240), raw, "raw", "BGR;16"))
        return out
    finally:
        sim.terminate()
        sim.wait()


def font(size):
    for path in ("/System/Library/Fonts/Menlo.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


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
            start = len(os.path.commonprefix([before, line]))
            tail = len(os.path.commonprefix([before[start:][::-1], line[start:][::-1]]))
            typed, rest = line[start: len(line) - tail], line[len(line) - tail:]
            for n in [*range(0, len(typed), max(1, math.ceil(len(typed) / 12))), len(typed)]:
                lines[row] = line[:start] + typed[:n] + rest
                show(row, start + n)
        moved += (d - c) - (b - a)
    return steps


def picture(code, caret, screen, saved):
    sheet = Image.new("RGB", (1000, 460), (245, 245, 247))
    draw = ImageDraw.Draw(sheet)
    draw.rounded_rectangle((20, 20, 580, 440), 18, (24, 24, 28))
    draw.text((44, 38), "ball.lua", (150, 150, 158), font(14))
    draw.text((476, 38), "Live", (43, 227, 90) if saved else (150, 150, 158), font(14))
    draw.ellipse((456, 41, 466, 51), (43, 227, 90) if saved else (90, 90, 98))
    line, column = code[:caret].count("\n"), caret - (code[:caret].rfind("\n") + 1)
    f = font(14)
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
    with tempfile.TemporaryDirectory() as folder:
        with ThreadPoolExecutor() as pool:
            jobs = [pool.submit(screens, Path(folder) / str(i), app, 1.6, PORT + i) for i, app in enumerate(apps)]
            shown = [job.result() for job in jobs]
    frames, k = [], 0
    for i, app in enumerate(apps):
        if i:
            for code, caret in typing(apps[i - 1], app):
                frames.append(picture(code, caret, shown[i - 1][k % len(shown[i - 1])], False))
                k += 1
            for _ in range(4):  # the pause after which Live runs it
                frames.append(picture(app, len(app), shown[i - 1][k % len(shown[i - 1])], False))
                k += 1
        for screen in shown[i]:
            frames.append(picture(app, 0, screen, True))
        k = 0
    frames[0].save(OUT, save_all=True, append_images=frames[1:], duration=int(STEP * 1000), loop=0, quality=80, method=4)
    print("wrote", OUT.relative_to(ROOT), f"({OUT.stat().st_size // 1024} KB, {len(frames) * STEP:.0f} s)")


if __name__ == "__main__":
    main()
