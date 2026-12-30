# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Makes docs/images/edge-light.webp: a made-up agent at work, its question, and the answer, with the ring of light and
the side lights. It records the real firmware in the emulator (build that first: python3 firmware/sim/build.py).

    python3 -m tools.pictures.edge_light
"""

import time

from PIL import Image, ImageChops, ImageDraw, ImageFilter

from tools.device import picture_of
from tools.emulator import FRAME, Emulator
from tools.pictures import IMAGES, save_frames

STEP = 1 / 20


def side_lights(raw):
    """The desk behind the device, lit by its ten lights: five down the left, then five up the right."""
    glow = Image.new("RGB", (210, 145))
    draw = ImageDraw.Draw(glow)
    for i in range(10):
        colour = tuple(
            min(255, int(255 * (v / 90) ** (1 / 2.2))) for v in raw[i * 3 : i * 3 + 3]
        )  # as bright as an LED looks
        x, y = (15, 22 + i * 20) if i < 5 else (187, 22 + (9 - i) * 20)
        draw.rectangle((x, y, x + 8, y + 19), fill=colour)
    wide, near = glow.filter(ImageFilter.GaussianBlur(13)), glow.filter(ImageFilter.GaussianBlur(4))
    glow = ImageChops.add(wide.point(lambda v: min(255, int(v * 1.6))), near)
    return ImageChops.add(Image.new("RGB", (840, 580), (13, 13, 16)), glow.resize((840, 580), Image.BICUBIC))


def device(frame):
    """One frame, as the screen of a device on a desk."""
    sheet = side_lights(frame[FRAME:])
    draw = ImageDraw.Draw(sheet)
    draw.rounded_rectangle((68, 18, 772, 562), 52, (32, 32, 36))
    draw.rounded_rectangle((86, 36, 754, 544), 30, (0, 0, 0))
    sheet.paste(picture_of(frame).resize((640, 480), Image.LANCZOS), (100, 50))
    return sheet


def main():
    with Emulator() as owly:
        owly.say(
            {
                "cmd": "agent",
                "sid": "demo-1",
                "agent": "claude",
                "host": "laptop",
                "state": "running",
                "proj": "weather-app",
                "task": "Fix the failing test",
                "msg": "Reading forecast.py",
            }
        )
        owly.say("page 3")
        time.sleep(1.2)
        frames = list(owly.record(3, STEP))
        owly.say({"cmd": "ask", "id": "a1", "agent": "claude", "tool": "Bash", "hint": "npm test", "host": "laptop"})
        frames += owly.record(3, STEP)
        owly.say("press 264 209 1100")  # Approve
        frames += owly.record(2.4, STEP)
    save_frames([device(frame) for frame in frames], IMAGES / "edge-light.webp", STEP, quality=82, method=4)


if __name__ == "__main__":
    main()
