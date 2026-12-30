# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes the pictures in docs/images from an Owly on USB, with made-up content only. Stop the bridge first.

    python3 -m tools.pictures.screenshots

The Claude Code pictures (docs/images/claude-*.png) are not taken here, because they show a real session and are checked
by eye for names and paths before they are published. Once they are in place, tools.pictures.demo_gif joins them into
demo.gif.
"""

import time

from tools.device import Device
from tools.pictures import IMAGES, wrote

DARK, LIGHT = 1, 2
# The appearance and the colour (its place in THEMES) of each picture. Owly has eleven themes, and showing several is
# the point. What is not listed is dark with the brand's colour.
LOOKS = {
    "agents": (DARK, 1),
    "inbox": (DARK, 3),
    "apps": (DARK, 8),
    "calc": (DARK, 1),
    "clock": (DARK, 9),
    "settings": (DARK, 8),
    "pet": (LIGHT, 10),
    "meet": (LIGHT, 10),
    "weather": (DARK, 9),
    "cards": (DARK, 3),
    "cards-new": (DARK, 1),
    "cards-work": (DARK, 1),
    "cards-preview": (DARK, 8),
    "card-dots": (DARK, 9),
    "play": (DARK, 6),
    "music": (DARK, 2),
}


class Camera:
    def __init__(self, device):
        self.device = device

    def take(self, name):
        """The screen as it is, in the theme chosen for this picture."""
        appearance, colour = LOOKS.get(name, (DARK, 0))
        self.device.say(f"look {appearance} {colour}", 1.2)
        path = IMAGES / f"{name}.png"
        self.device.picture().save(path, optimize=True)
        wrote(path)
        time.sleep(1.5)

    def page(self, number, name):
        self.device.page(number, 2.0)
        self.take(name)


def quiet_pages(owly, camera):
    camera.page(0, "home")
    owly.hold(60, 200, 1200, 1.5)  # a dock icon: every app at once
    camera.take("apps-all")
    owly.page(0, 1)
    for number, name in ((1, "apps"), (10, "calc"), (15, "clock")):
        camera.page(number, name)


def busy_pages(owly, camera):
    owly.send(cmd="note", app="Mail", title="Build passed", body="main is green again after the last fix.")
    owly.send(cmd="note", app="Calendar", title="Stand-up at 10:00", body="Daily, 15 minutes.")
    owly.say("music Night Drive")  # the console's test song: it is not counted in the music history
    owly.send(
        cmd="agent",
        sid="demo-1",
        agent="claude",
        host="laptop",
        state="running",
        proj="owly",
        task="Add swipe to clear",
        msg="Editing ui.cpp",
        todo={"done": 2, "total": 4, "now": "Test on the device"},
    )
    owly.send(
        cmd="agent",
        sid="demo-2",
        agent="codex",
        host="desktop",
        state="waiting",
        proj="site",
        task="Write the release notes",
        msg="Needs you",
    )
    time.sleep(8)  # let the pop-ups go
    for number, name in ((0, "home-busy"), (3, "agents"), (2, "inbox")):
        camera.page(number, name)


def weather(owly, camera):
    owly.send(cmd="place", name="Springfield", lat=39.78, lon=-89.65)
    owly.send(cmd="weather", t=214, code=2, day=1, hi=24, lo=14, rain=20, wind=11)
    camera.page(19, "weather")
    owly.send(cmd="place", off=True)


def cards(owly, camera):
    back = (22, 14)
    owly.say("card clear", 1)
    owly.say("card test", 2)
    camera.page(20, "cards")
    owly.touch(272, 43, 1.5)  # New
    camera.take("cards-new")
    owly.touch(160, 94, 1.5)  # Work
    camera.take("cards-work")
    owly.touch(160, 92, 1.8)  # the first template, as a preview before it becomes a card
    camera.take("cards-preview")
    owly.page(20)
    owly.touch(160, 75, 1.8)  # the first card, shown
    camera.take("card")
    owly.touch(*back, 1.2)
    owly.touch(160, 160, 1.8)  # the third
    camera.take("card-dots")
    owly.touch(*back, 1.2)
    owly.say("card clear", 1)


def the_rest(owly, camera):
    camera.page(8, "play")
    owly.say("demo", 1)
    camera.page(7, "pet")
    camera.page(9, "settings")
    owly.page(0, 1)
    owly.say("friend Pip 1", 2.0)  # a made-up owl arrives; the greeting closes by itself
    camera.take("meet")
    time.sleep(9)
    owly.say("friends forget", 1)
    owly.page(0, 1)  # wakes the screen
    owly.say("welcome", 2.5)  # first-time setup, as a new owner sees it
    camera.take("setup")
    owly.touch(56, 210, 1.5)  # Skip
    owly.page(0, 1)


def main():
    owly = Device()
    owly.start()
    owly.made_up()
    camera = Camera(owly)
    for part in (quiet_pages, busy_pages, weather, cards, the_rest):
        part(owly, camera)
    owly.restart()


if __name__ == "__main__":
    main()
