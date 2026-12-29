# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Makes docs/images/edge-light.webp: a made-up agent at work, its question, and the answer, with the ring of light and the side lights.

It records the real firmware in the emulator. Build that first (python3 firmware/sim/build.py). Needs Pillow:

    python3 firmware/tools/edge_light.py
"""
import json
import os
import subprocess
import tempfile
import time
import urllib.request
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "docs/images/edge-light.webp"
PORT = 8821
STEP = 1 / 20
PIXELS = 320 * 240 * 2


def side_lights(raw):
    """The desk behind the device, lit by its ten lights: five down the left, then five up the right."""
    glow = Image.new("RGB", (210, 145))
    draw = ImageDraw.Draw(glow)
    for i in range(10):
        colour = tuple(min(255, int(255 * (v / 90) ** (1 / 2.2))) for v in raw[i * 3:i * 3 + 3])  # as bright as an LED looks
        x, y = (15, 22 + i * 20) if i < 5 else (187, 22 + (9 - i) * 20)
        draw.rectangle((x, y, x + 8, y + 19), fill=colour)
    wide, near = glow.filter(ImageFilter.GaussianBlur(13)), glow.filter(ImageFilter.GaussianBlur(4))
    glow = ImageChops.add(wide.point(lambda v: min(255, int(v * 1.6))), near)
    return ImageChops.add(Image.new("RGB", (840, 580), (13, 13, 16)), glow.resize((840, 580), Image.BICUBIC))


def main():
    frames = []
    with tempfile.TemporaryDirectory() as card:
        sim = subprocess.Popen([str(ROOT / "firmware/sim/build/owly-sim")],
                               env={**os.environ, "OWLY_SIM_CARD": card, "OWLY_SIM_PORT": str(PORT)},
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        def ask(path, line=None):
            request = urllib.request.Request(f"http://127.0.0.1:{PORT}{path}", line, {"X-Owly": "1"})
            return urllib.request.urlopen(request, timeout=5).read()

        def say(line):
            ask("/console", (line if isinstance(line, str) else json.dumps(line)).encode())

        def record(seconds):
            began = time.time()
            for i in range(int(seconds / STEP)):
                time.sleep(max(0, began + i * STEP - time.time()))
                raw = ask("/frame")
                screen = Image.frombytes("RGB", (320, 240), raw[:PIXELS], "raw", "BGR;16").resize((640, 480), Image.LANCZOS)
                sheet = side_lights(raw[PIXELS:])
                draw = ImageDraw.Draw(sheet)
                draw.rounded_rectangle((68, 18, 772, 562), 52, (32, 32, 36))
                draw.rounded_rectangle((86, 36, 754, 544), 30, (0, 0, 0))
                sheet.paste(screen, (100, 50))
                frames.append(sheet)

        try:
            time.sleep(5)
            say("touch 39 210")  # Skip, on the welcome screen of a new Owly
            time.sleep(1.5)
            say({"cmd": "agent", "sid": "demo-1", "agent": "claude", "host": "laptop", "state": "running", "proj": "weather-app",
                 "task": "Fix the failing test", "msg": "Reading forecast.py"})
            say("page 3")
            time.sleep(1.2)
            record(3)
            say({"cmd": "ask", "id": "a1", "agent": "claude", "tool": "Bash", "hint": "npm test", "host": "laptop"})
            record(3)
            say("press 264 209 1100")  # Approve
            record(2.4)
        finally:
            sim.terminate()
            sim.wait()
    frames[0].save(OUT, save_all=True, append_images=frames[1:], duration=int(STEP * 1000), loop=0, quality=82, method=4)
    print("wrote", OUT.relative_to(ROOT), f"({OUT.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
