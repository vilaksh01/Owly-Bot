# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes the pictures in docs/images from an Owly on USB, with made-up content only.

Bluetooth is switched off and your messages are cleared from the screen first (until the next
restart), so nothing personal can end up in a picture. Needs pyserial. Stop the bridge first.
    python firmware/tools/screenshots.py            (OWLY_PORT=/dev/... to choose the serial port)

The Claude Code pictures (docs/images/claude-*.png) are not taken here, because they show a real session and are checked by
eye for names and paths before they are published. Once they are in place, `python firmware/tools/make_demo_gif.py`
joins them into docs/images/demo.gif.
"""
import glob, json, os, struct, sys, time, zlib, serial

OUT = os.environ.get("OWLY_OUT") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs", "images")
W, H = 320, 240
ports = [os.environ["OWLY_PORT"]] if os.environ.get("OWLY_PORT") else (
    glob.glob("/dev/cu.usbserial*") + glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*"))
if not ports:
    sys.exit("no serial port: plug Owly in, or set OWLY_PORT")
port = serial.Serial()
port.port, port.baudrate, port.timeout = ports[0], 115200, 0.3
port.dtr = port.rts = False
port.open()


def say(line, wait=0.8):
    port.write((line + "\n").encode())
    end = time.time() + wait
    while time.time() < end:
        port.readline()


def send(wait=0.4, **message):
    say(json.dumps(message), wait)


def shot():
    """The screen as rows of RGB bytes."""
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
    time.sleep(1.5)
    rows = []
    for y in range(H):
        row = bytearray()
        for x in range(W):
            v = raw[(y * W + x) * 2] | raw[(y * W + x) * 2 + 1] << 8
            row += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
        rows.append(bytes(row))
    return rows


def png(name, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    width, height = len(rows[0]) // 3, len(rows)
    with open(os.path.join(OUT, name + ".png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + r for r in rows), 9)) + chunk(b"IEND", b""))
    print("wrote", name + ".png")


# The theme of each picture: (appearance 1 dark / 2 light, colour index in THEMES). Owly has eleven; showing several is
# the point. Anything not listed is dark with the brand colour, Signal.
LOOKS = {"home": (1, 0), "home-busy": (1, 0), "agents": (1, 1), "inbox": (1, 3), "apps": (1, 8), "calc": (1, 1),
         "clock": (1, 9), "settings": (1, 8), "pet": (2, 10), "meet": (2, 10), "setup": (1, 0), "weather": (1, 9),
         "cards": (1, 3), "cards-new": (1, 1), "cards-work": (1, 1), "cards-preview": (1, 8), "card": (1, 0),
         "card-dots": (1, 9), "card-owl": (1, 3), "play": (1, 6), "music": (1, 2)}


def grab(name):
    """Takes the picture of the screen as it is, in the theme chosen for it."""
    appearance, colour = LOOKS.get(name, (1, 0))
    say(f"look {appearance} {colour}", 1.2)
    png(name, shot())


def page(number, name, wait=2.0):
    say(f"page {number}", wait)
    grab(name)


time.sleep(8)                      # opening the port restarts the board
say("demo", 4)
say("demo", 1)                     # again, once the links have closed
say("petname Pebble", 0.5)        # not the owner's own owl's name
say("look 1 0", 1.5)               # dark, in the brand colour; not saved. Each picture then sets its own look
say("page 0", 1.5)
grab("home")
page(1, "apps")
page(10, "calc")
page(15, "clock")

send(cmd="note", app="Mail", title="Build passed", body="main is green again after the last fix.")
send(cmd="note", app="Calendar", title="Stand-up at 10:00", body="Daily, 15 minutes.")
say("music Night Drive", 0.8)         # the console's test song: it is not counted in the music history
send(cmd="agent", sid="demo-1", agent="claude", host="laptop", state="running", proj="owly",
     task="Add swipe to clear", msg="Editing ui.cpp", todo={"done": 2, "total": 4, "now": "Test on the device"})
send(cmd="agent", sid="demo-2", agent="codex", host="desktop", state="waiting", proj="site",
     task="Write the release notes", msg="Needs you")
time.sleep(8)                      # let the pop-ups go
say("page 0", 1.5)
grab("home-busy")
page(3, "agents")
page(2, "inbox")

# The weather and the cards, with a made-up place and made-up cards (the place is taken away again)
send(cmd="place", name="Springfield", lat=39.78, lon=-89.65)
send(cmd="weather", t=214, code=2, day=1, hi=24, lo=14, rain=20, wind=11)
page(19, "weather")
send(cmd="place", off=True)
say("card clear", 1)
say("card test", 2)
page(20, "cards")
say("touch 272 43", 1.5)           # New
grab("cards-new")
say("touch 160 94", 1.5)           # Work
grab("cards-work")
say("touch 160 92", 1.8)           # the first template, as a preview before it becomes a card
grab("cards-preview")
say("page 20", 1.5)
say("touch 160 75", 1.8)           # the first card, shown
grab("card")
say("touch 22 14", 1.2)
say("touch 160 160", 1.8)          # the third card
grab("card-dots")
say("touch 22 14", 1.2)
say("drag 160 200 160 100", 1.0)   # the fourth, the owl's, is below the fold
say("touch 160 205", 1.8)
grab("card-owl")
say("card clear", 1)
page(8, "play")

say("demo", 1)
page(7, "pet")
page(9, "settings")
say("page 0", 1)
say("friend Pip 1", 2.0)           # a made-up owl arrives; the greeting closes by itself
grab("meet")
time.sleep(9)
say("friends forget", 1)
say("page 0", 1)                  # wakes the screen
say("welcome", 2.5)                # first-time setup, as a new owner sees it
grab("setup")
say("touch 56 210", 1.5)           # Skip
say("page 0", 1)
print("Done. Restart Owly to get Bluetooth and your messages back.")
