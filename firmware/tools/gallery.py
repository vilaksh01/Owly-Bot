# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes a picture of every screen into docs/images/screens, and runs the layout audit on each one.

    python firmware/tools/gallery.py        (OWLY_PORT=/dev/... to choose the serial port; needs pyserial and Pillow)

Opening the port restarts Owly. `demo` clears your messages from the screen, turns Bluetooth off and saves nothing until the
next restart. Wi-Fi and Recorder are not photographed, because they show your networks and recordings. Look at every
picture before you publish it: lists such as to-do and scripts show what is on your own Owly.
"""
import json
import os
import sys
import time

from owl_faces import OUT, open_port, say, shot

SCREENS = os.path.join(OUT, "screens")
PAGES = (("files", 6), ("play", 8), ("calc", 10), ("focus", 11), ("scripts", 12), ("clock", 15), ("todo", 16), ("notes", 17),
         ("spend", 18), ("weather", 19), ("cards", 20), ("torch", 21), ("pet", 7))


def audit(port, name):
    """How many things on this screen are cut off or overlap."""
    port.reset_input_buffer()
    port.write(b"audit\n")
    end = time.time() + 3
    while time.time() < end:
        line = port.readline().decode("utf-8", "replace").strip()
        if line.startswith("audit done"):
            return int(line.split()[2])
        if line.startswith("audit"):
            print(f"  {name}: {line}")
    return -1


def main():
    os.makedirs(SCREENS, exist_ok=True)
    port = open_port()
    failed = []

    def take(name, *commands, wait=1.8):
        for command in commands:
            say(port, command, wait)
        shot(port).save(os.path.join(SCREENS, name + ".png"), optimize=True)
        time.sleep(1.0)
        say(port, "?", 0.5)
        problems = audit(port, name)
        print(f"{name}: {problems} layout problems")
        if problems:
            failed.append(name)

    def send(**message):
        say(port, json.dumps(message), 0.4)

    time.sleep(8)                      # opening the port restarts the board
    say(port, "demo", 4)
    say(port, "demo", 1)               # again, once the links have closed
    say(port, "petname Pebble", 0.5)   # not the name of your own owl
    say(port, "look 1 0", 1.5)
    take("home", "page 0")
    take("apps-1", "page 1")
    take("apps-2", "drag 270 120 50 120")
    take("apps-bubbles", "page 0", "bubbles", "page 1")
    say(port, "grid", 0.5)
    for name, number in PAGES:
        take(name, f"page {number}")
    take("settings-1", "page 9")
    for part in (2, 3, 4):
        take(f"settings-{part}", "drag 160 200 160 60")
    send(cmd="note", app="Mail", title="Build passed", body="main is green again after the last fix.")
    send(cmd="note", app="Calendar", title="Stand-up at 10:00", body="Daily, 15 minutes.")
    send(cmd="agent", sid="d1", agent="claude", host="laptop", state="running", proj="owly", task="Add swipe to clear",
         msg="Editing ui.cpp", todo={"done": 2, "total": 4, "now": "Test on the device"})
    send(cmd="agent", sid="d2", agent="codex", host="desktop", state="waiting", proj="site", task="Write the release notes",
         msg="Release notes")
    time.sleep(8)                      # let the pop-ups go
    take("inbox", "page 2")
    take("agents", "page 3")
    take("player", "music Night Drive", "page 4")
    say(port, "music off")
    take("control-panel", "page 0", "panel")
    say(port, "page 0", 1)
    take("call", "call")
    say(port, "call off", 1)
    for number in range(1, 6):
        say(port, "page 0", 1)
        take(f"saver-{number}", f"saver {number}", wait=3)
    say(port, "page 0", 1)
    take("welcome", "welcome", wait=2.5)
    say(port, "touch 56 210", 1.5)     # Skip
    port.rts = True                    # restart into your own settings
    time.sleep(0.2)
    port.rts = False
    if failed:
        sys.exit("fix these screens: " + ", ".join(failed))
    print("every screen passed the audit")


if __name__ == "__main__":
    main()
