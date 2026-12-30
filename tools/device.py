# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""An Owly on the USB cable: press its screen and read what it shows, through its console's test commands.

    with Device() as owly:
        owly.made_up()
        owly.picture().show()

Opening the port restarts the device, and so does leaving the `with`. Until then `demo` keeps your own content off the
screen. Needs pyserial. OWLY_SERIAL chooses the port when there are several.
"""

import json
import os
import re
import sys
import time

WIDTH, HEIGHT = 320, 240
FAULT = re.compile(r"Guru|task_wdt|abort\(\)|^rst:|Backtrace")
USB_CHIPS = (0x10C4, 0x1A86, 0x303A)  # the makers of the USB chips on these boards: Silicon Labs, WCH, Espressif
STARTS_IN = 8  # seconds from opening the port to a screen that answers


def serial_port():
    """The name of the port Owly is on, or a way out that says what to do."""
    from serial.tools import list_ports

    chosen = os.environ.get("OWLY_SERIAL")
    found = [chosen] if chosen else sorted(port.device for port in list_ports.comports() if port.vid in USB_CHIPS)
    if not found:
        sys.exit("no serial port: plug Owly in, or set OWLY_SERIAL")
    return found[0]


class Device:
    def __init__(self):
        import serial

        self.port = serial.Serial()
        self.port.port, self.port.baudrate, self.port.timeout = serial_port(), 115200, 0.3
        self.port.dtr = self.port.rts = False
        self.port.open()
        self.faults = []  # what it said that no working device says

    def __enter__(self):
        self.start()
        return self

    def __exit__(self, *_):
        try:
            self.restart()  # your own content is back on its screen, also when something went wrong
        except OSError:
            pass  # the cable is out, which is what went wrong
        finally:
            self.close()

    def start(self):
        time.sleep(STARTS_IN)
        self.port.reset_input_buffer()  # the restart itself is no fault

    def close(self):
        self.port.close()

    def restart(self):
        self.port.rts = True
        time.sleep(0.2)
        self.port.rts = False

    def line(self):
        text = self.port.readline().decode("utf-8", "replace").rstrip()
        if FAULT.search(text):
            self.faults.append(text)
            print("DEVICE:", text)
        return text

    def say(self, command, wait=0.8, until=None):
        """Type a console command. Returns the lines that came back, up to `until` or for `wait` seconds."""
        while self.port.in_waiting:
            self.line()
        self.port.write((command + "\n").encode())
        lines, end = [], time.monotonic() + wait
        while time.monotonic() < end and not (until and lines and lines[-1].startswith(until)):
            line = self.line()
            if line:
                lines.append(line)
        return lines

    def send(self, wait=0.4, **message):
        """A message, as the bridge would send it."""
        self.say(json.dumps(message), wait)

    def made_up(self):
        """Nothing of yours on the screen, no links, and nothing saved, until the next restart."""
        self.say("demo", 4)
        self.say("demo", 1)  # again, once the links have closed
        self.say("petname Pebble", 0.5)

    # ---- what the screen shows
    def texts(self):
        """[(x, y, words)] of every label on the screen."""
        found = (re.match(r"text (-?\d+),(-?\d+) (.*)", line) for line in self.say("texts", 4, "text end"))
        return [(int(match[1]), int(match[2]), match[3]) for match in found if match]

    def words(self):
        return [words for _, _, words in self.texts()]

    def find(self, words, exact=True):
        """Where that label is, or None. Without `exact`, any label that has the words in it."""
        return next(((x, y) for x, y, text in self.texts() if (text == words if exact else words in text)), None)

    def shows(self, *words):
        """Whether each of these is somewhere on the screen."""
        everything = self.words()
        return all(any(part in text for text in everything) for part in words)

    def wait_for(self, words, limit=8.0):
        end = time.monotonic() + limit
        while time.monotonic() < end:
            if self.shows(words):
                return True
            time.sleep(0.3)
        return False

    def audit(self):
        """What is cut off, overlaps or is too faint on this screen."""
        lines = self.say("audit", 3, "audit done")
        return [line for line in lines if line.startswith("audit") and not line.startswith("audit done")]

    def frame(self):
        """The screen's pixels, two bytes each (RGB565, low byte first)."""
        self.port.reset_input_buffer()
        self.port.write(b"shot\n")
        end = time.monotonic() + 10
        while time.monotonic() < end:
            line = self.port.readline()
            if line.startswith(b"SHOT "):
                self.port.timeout = 20
                size = int(line.split()[1])
                try:
                    frame = self.port.read(size)
                finally:
                    self.port.timeout = 0.3
                if len(frame) < size:
                    raise TimeoutError(f"the screenshot stopped after {len(frame)} of {size} bytes")
                return frame
        raise TimeoutError("no screenshot came back")

    def picture(self):
        """The screen as a Pillow image."""
        return picture_of(self.frame())

    # ---- pressing it
    def touch(self, x, y, wait=0.7):
        self.say(f"touch {x} {y}", wait)

    def hold(self, x, y, milliseconds, wait=2.5):
        self.say(f"press {x} {y} {milliseconds}", wait)

    def tap(self, words, exact=True, wait=1.2):
        """Press the label with these words."""
        at = self.find(words, exact)
        if not at:
            raise AssertionError(f"{words!r} is not on the screen, which shows: " + " | ".join(self.words()))
        self.touch(*at, wait)

    def page(self, number, wait=1.5):
        self.say(f"page {number}", wait)

    def linked(self, limit=45.0):
        """Wait until a computer's bridge is connected."""
        end = time.monotonic() + limit
        while time.monotonic() < end:
            if any("bridge=1" in line for line in self.say("who", 1)):
                return True
        return False


def picture_of(frame):
    from PIL import Image

    return Image.frombytes("RGB", (WIDTH, HEIGHT), frame[: WIDTH * HEIGHT * 2], "raw", "BGR;16")
