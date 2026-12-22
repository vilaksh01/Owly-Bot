# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes docs/images/owl-faces.png: every mood of the owl, from an Owly on USB.

    python firmware/tools/owl_faces.py        (OWLY_PORT=/dev/... to choose the serial port; needs pyserial and Pillow)

Opening the port restarts Owly, and `demo` turns Bluetooth off until the next restart, so nothing of yours is on the screen and
no stray log line can land in the picture data. A frame is thrown away and taken again when the clock under the face is not
where it belongs (the picture was shifted), or when a wink or a blink was caught with its eyes open.
"""
import glob
import os
import sys
import time

import serial
from PIL import Image, ImageDraw, ImageFont

OUT = os.environ.get("OWLY_OUT") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs", "images")
W, H = 320, 240
# The names are in the order of `Mood` in core/owl_mind.h, which is also what `owl N` takes.
NAMES = ["Awake", "Wink (left)", "Happy", "Blink twice", "Surprised", "Wink (right)", "Asleep", "Angry", "Sad", "Focused",
         "Side-eye", "Dizzy", "Love", "Yawn", "Curious", "Looking", "Playful", "Grumpy", "Hot", "Groove", "Charging", "Low",
         "Full"]
WINKS, BLINK = (1, 5), 3
# Seconds to wait after `owl N` before the picture is taken. A wink is shut from 120 to 650 ms and a sleeper's eyes are
# closed after 1.4 s; a double blink is only shut for a moment, so it is tried at several delays.
DELAY = {1: 0.25, 5: 0.25, 6: 2.2}
BLINK_DELAYS = (0.0, 0.03, 0.06, 0.09, 0.12, 0.15)
TRIES = 3


def open_port():
    names = [os.environ["OWLY_PORT"]] if os.environ.get("OWLY_PORT") else (
        glob.glob("/dev/cu.usbserial*") + glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*"))
    if not names:
        sys.exit("no serial port: plug Owly in, or set OWLY_PORT")
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = names[0], 115200, 0.3
    port.dtr = port.rts = False
    port.open()
    return port


def say(port, line, wait=0.8):
    port.write((line + "\n").encode())
    end = time.time() + wait
    while time.time() < end:
        port.readline()


def shot(port):
    """The screen as an image."""
    port.reset_input_buffer()
    port.write(b"shot\n")
    end = time.time() + 10
    while time.time() < end:
        line = port.readline()
        if line.startswith(b"SHOT "):
            port.timeout = 20
            raw = port.read(int(line.split()[1]))
            port.timeout = 0.3
            break
    else:
        sys.exit("no screenshot came back")
    pixels = []
    for i in range(0, W * H * 2, 2):
        v = raw[i] | raw[i + 1] << 8
        pixels.append(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
    image = Image.new("RGB", (W, H))
    image.putdata(pixels)
    return image


def clock_centre(image):
    """Where the clock under the face is, from the left; about 172 when the picture is whole."""
    grey = image.convert("L").crop((100, 196, 240, 232))
    xs = [x for x in range(grey.width) for y in range(grey.height) if grey.getpixel((x, y)) > 60]
    return sum(xs) / len(xs) + 100 if xs else -1


def whites(image):
    """How much of the face is eye-white, in all and in its left and right halves."""
    grey = image.convert("L").crop((0, 34, W, 184))

    def count(box):
        return sum(1 for v in grey.crop(box).tobytes() if v > 200)

    return count((0, 0, W, 150)), count((0, 0, W // 2, 150)), count((W // 2, 0, W, 150))


def face(port, mood):
    """The best of a few pictures of one mood, or None if every one was shifted."""
    best = None
    delays = BLINK_DELAYS if mood == BLINK else (DELAY.get(mood, 0.5),) * TRIES
    for delay in delays:
        say(port, "saver 5", 1.0)
        say(port, f"owl {mood}", 0.05)
        time.sleep(delay)
        image = shot(port)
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
    font = ImageFont.load_default()
    for path in ("/System/Library/Fonts/Helvetica.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                 "C:/Windows/Fonts/segoeui.ttf"):
        if os.path.exists(path):
            font = ImageFont.truetype(path, 15)
            break
    w, h, label, gap, columns = 240, 112, 26, 8, 4
    rows = (len(faces) + columns - 1) // columns
    out = Image.new("RGB", (columns * (w + gap) + gap, rows * (h + label + gap) + gap), (11, 11, 13))
    draw = ImageDraw.Draw(out)
    for i, image in enumerate(faces):
        x, y = gap + i % columns * (w + gap), gap + i // columns * (h + label + gap)
        out.paste(image.crop((0, 34, W, 184)).resize((w, h), Image.LANCZOS), (x, y))
        draw.text((x + 2, y + h + 5), f"{i}  {NAMES[i]}", fill=(235, 233, 228), font=font)
    return out


def main():
    port = open_port()
    time.sleep(8)                      # opening the port restarts the board
    say(port, "demo", 4)
    say(port, "demo", 1)               # again, once the links have closed
    faces = []
    for mood in range(len(NAMES)):
        print(mood, NAMES[mood])
        image = face(port, mood)
        if image is None:
            sys.exit(f"every picture of {NAMES[mood]} was shifted: nothing was written")
        faces.append(image)
    say(port, "page 0", 1)
    path = os.path.join(OUT, "owl-faces.png")
    sheet(faces).save(path, optimize=True)
    print("wrote", os.path.relpath(path), f"({os.path.getsize(path) // 1024} KB). Restart Owly to get Bluetooth back.")


if __name__ == "__main__":
    main()
