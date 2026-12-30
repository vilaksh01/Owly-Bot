# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes docs/images/owl-faces.png: every mood of the owl, from an Owly on USB.

    python3 -m tools.pictures.owl_faces

Bluetooth is off meanwhile, so no stray log line can land in the picture data. A frame is thrown away and taken again
when the clock under the face is not where it belongs (the picture was shifted), or when a wink or a blink was caught
with its eyes open.
"""

import sys
import time

from PIL import Image, ImageDraw

from tools.device import WIDTH, Device
from tools.pictures import IMAGES, font, wrote

# The names are in the order of `Mood` in core/owl/owl_mind.h, which is also what `owl N` takes.
NAMES = [
    "Awake",
    "Wink (left)",
    "Happy",
    "Blink twice",
    "Surprised",
    "Wink (right)",
    "Asleep",
    "Angry",
    "Sad",
    "Focused",
    "Side-eye",
    "Dizzy",
    "Love",
    "Yawn",
    "Curious",
    "Looking",
    "Playful",
    "Grumpy",
    "Hot",
    "Groove",
    "Charging",
    "Low",
    "Full",
]
WINKS, BLINK = (1, 5), 3
# Seconds to wait after `owl N` before the picture is taken. A wink is shut from 120 to 650 ms and a sleeper's eyes are
# closed after 1.4 s; a double blink is only shut for a moment, so it is tried at several delays.
DELAY = {1: 0.25, 5: 0.25, 6: 2.2}
BLINK_DELAYS = (0.0, 0.03, 0.06, 0.09, 0.12, 0.15)
TRIES = 3


def clock_centre(image):
    """Where the clock under the face is, from the left; about 172 when the picture is whole."""
    grey = image.convert("L").crop((100, 196, 240, 232))
    xs = [x for x in range(grey.width) for y in range(grey.height) if grey.getpixel((x, y)) > 60]
    return sum(xs) / len(xs) + 100 if xs else -1


def whites(image):
    """How much of the face is eye-white, in all and in its left and right halves."""
    grey = image.convert("L").crop((0, 34, WIDTH, 184))

    def count(box):
        return sum(1 for v in grey.crop(box).tobytes() if v > 200)

    return count((0, 0, WIDTH, 150)), count((0, 0, WIDTH // 2, 150)), count((WIDTH // 2, 0, WIDTH, 150))


def face(owly, mood):
    """The best of a few pictures of one mood, or None if every one was shifted."""
    best = None
    delays = BLINK_DELAYS if mood == BLINK else (DELAY.get(mood, 0.5),) * TRIES
    for delay in delays:
        owly.say("saver 5", 1.0)
        owly.say(f"owl {mood}", 0.05)
        time.sleep(delay)
        image = owly.picture()
        if not 165 <= clock_centre(image) <= 180:
            print(f"  {NAMES[mood]}: shifted, again")
            continue
        total, left, right = whites(image)
        score = abs(left - right) if mood in WINKS else -total if mood == BLINK else 0
        if best is None or score > best[0]:
            best = (score, image)
        if mood not in WINKS and mood != BLINK:
            break
    return best[1] if best else None


def sheet(faces):
    w, h, label, gap, columns = 240, 112, 26, 8, 4
    rows = (len(faces) + columns - 1) // columns
    out = Image.new("RGB", (columns * (w + gap) + gap, rows * (h + label + gap) + gap), (11, 11, 13))
    draw = ImageDraw.Draw(out)
    for i, image in enumerate(faces):
        x, y = gap + i % columns * (w + gap), gap + i // columns * (h + label + gap)
        out.paste(image.crop((0, 34, WIDTH, 184)).resize((w, h), Image.LANCZOS), (x, y))
        draw.text((x + 2, y + h + 5), f"{i}  {NAMES[i]}", fill=(235, 233, 228), font=font(15))
    return out


def main():
    owly = Device()
    owly.start()
    owly.made_up()
    faces = []
    for mood, name in enumerate(NAMES):
        print(mood, name)
        image = face(owly, mood)
        if image is None:
            sys.exit(f"every picture of {name} was shifted: nothing was written")
        faces.append(image)
    path = IMAGES / "owl-faces.png"
    sheet(faces).save(path, optimize=True)
    wrote(path)
    owly.restart()


if __name__ == "__main__":
    main()
