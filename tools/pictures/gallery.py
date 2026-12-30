# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes a picture of every screen into docs/images/screens, and runs the layout audit on each one.

    python3 -m tools.pictures.gallery

Wi-Fi and Recorder are not photographed, because they show your networks and recordings. Look at every picture before
you publish it: lists such as to-do and scripts show what is on your own Owly.
"""

import sys
import time

from tools.device import Device
from tools.pictures import IMAGES
from tools.pictures.made_up import busy

SCREENS = IMAGES / "screens"
PAGES = (
    ("files", 6),
    ("play", 8),
    ("calc", 10),
    ("focus", 11),
    ("scripts", 12),
    ("clock", 15),
    ("todo", 16),
    ("notes", 17),
    ("spend", 18),
    ("weather", 19),
    ("cards", 20),
    ("torch", 21),
    ("pet", 7),
)


class Gallery:
    def __init__(self, device):
        self.device, self.failed = device, []

    def take(self, name, *commands, wait=1.8):
        """Type the commands that lead to a screen, photograph it and check its layout."""
        for command in commands:
            self.device.say(command, wait)
        self.device.picture().save(SCREENS / f"{name}.png", optimize=True)
        time.sleep(1.0)
        self.device.say("?", 0.5)
        problems = self.device.audit()
        print(f"{name}: {len(problems)} layout problems", *problems, sep="\n  ")
        if problems:
            self.failed.append(name)


def quiet_screens(owly, gallery):
    owly.say("look 1 0", 1.5)
    gallery.take("home", "page 0")
    gallery.take("apps-1", "page 1")
    gallery.take("apps-2", "drag 270 120 50 120")
    gallery.take("apps-bubbles", "page 0", "bubbles", "page 1")
    owly.say("grid", 0.5)
    for name, number in PAGES:
        gallery.take(name, f"page {number}")
    gallery.take("settings-1", "page 9")
    for part in (2, 3, 4):
        gallery.take(f"settings-{part}", "drag 160 200 160 60")


def busy_screens(owly, gallery):
    busy(owly)
    gallery.take("inbox", "page 2")
    gallery.take("agents", "page 3")
    gallery.take("player", "page 4")
    owly.say("music off")


def computer(owly, gallery):
    """Three made-up minutes of a computer that has started to build something."""
    owly.send(cmd="usage", agent="claude", h5=42, d7=18, h5in=9000, d7in=260000)
    owly.send(cmd="usage", agent="codex", h5=12, d7=86, h5in=9000, d7in=90000)
    for step in range(36):
        busy_for = 14 + step * 7 % 23 + (step * 5 % 31 if step > 12 else 0)
        owly.send(0.1, cmd="pc", host="Studio", cpu=busy_for, mem=61, bat=80, chg=1)
    gallery.take("computer", "page 22")


def over_everything(owly, gallery):
    """What covers the page under it."""
    gallery.take("control-panel", "page 0", "panel")
    owly.page(0, 1)
    gallery.take("call", "call")
    owly.say("call off", 1)
    for number in range(1, 6):
        owly.page(0, 1)
        gallery.take(f"saver-{number}", f"saver {number}", wait=3)
    owly.page(0, 1)
    gallery.take("welcome", "welcome", wait=2.5)
    owly.touch(56, 210, 1.5)  # Skip


def main():
    SCREENS.mkdir(exist_ok=True)
    with Device() as owly:
        owly.made_up()
        gallery = Gallery(owly)
        for part in (quiet_screens, busy_screens, computer, over_everything):
            part(owly, gallery)
    if gallery.failed:
        sys.exit("fix these screens: " + ", ".join(gallery.failed))
    print("every screen passed the audit")


if __name__ == "__main__":
    main()
