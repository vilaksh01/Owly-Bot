# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Makes docs/images/edge-light.webp: a made-up agent at work, its question, and the answer, with the ring of light.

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

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "docs/images/edge-light.webp"
PORT = 8821
STEP = 1 / 20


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
                raw = ask("/frame")[: 320 * 240 * 2]
                screen = Image.frombytes("RGB", (320, 240), raw, "raw", "BGR;16").resize((640, 480), Image.LANCZOS)
                sheet = Image.new("RGB", (720, 560), (245, 245, 247))
                draw = ImageDraw.Draw(sheet)
                draw.rounded_rectangle((8, 8, 712, 552), 52, (32, 32, 36))
                draw.rounded_rectangle((26, 26, 694, 534), 30, (0, 0, 0))
                sheet.paste(screen, (40, 40))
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
