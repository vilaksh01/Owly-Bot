# SPDX-License-Identifier: Apache-2.0
"""Takes the pictures in docs/images from an Owly on USB, with made-up content only.

Bluetooth is switched off and your messages are cleared from the screen first (until the next
restart), so nothing personal can end up in a picture. Needs pyserial. Stop the bridge first.
    python firmware/tools/screenshots.py            (OWLY_PORT=/dev/... to choose the serial port)
"""
import glob, json, os, struct, sys, time, zlib, serial

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs", "images")
W, H = 320, 240
MOODS = {"awake": 0, "wink": 1, "happy": 2, "surprised": 4, "asleep": 6, "angry": 7, "sad": 8, "focused": 9,
         "side-eye": 10, "dizzy": 11, "love": 12, "yawn": 13, "curious": 14, "playful": 16, "grumpy": 17, "hot": 18}
SETTLE = {"asleep": 2.6, "yawn": 1.1, "playful": 1.1, "side-eye": 0.5}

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


def half(rows):
    """Half size, each pixel the average of four."""
    out = []
    for a, b in zip(rows[0::2], rows[1::2]):
        row = bytearray()
        for x in range(0, len(a), 6):
            row += bytes((a[x + c] + a[x + 3 + c] + b[x + c] + b[x + 3 + c]) // 4 for c in range(3))
        out.append(bytes(row))
    return out


def page(number, name, wait=2.0):
    say(f"page {number}", wait)
    png(name, shot())


time.sleep(8)                      # opening the port restarts the board
say("demo", 4)
say("demo", 1)                     # again, once the links have closed
say("petname Pebble", 0.5)        # not the owner's own owl's name
say("look 1 2", 1.5)               # Ocean, the look a new Owly starts with; not saved
say("page 0", 1.5)
png("home", shot())
page(1, "apps")
page(10, "calc")
page(15, "clock")

send(cmd="note", app="Mail", title="Build passed", body="main is green again after the last fix.")
send(cmd="note", app="Calendar", title="Stand-up at 10:00", body="Daily, 15 minutes.")
send(cmd="np", playing=True, title="Night Drive", artist="The Lanterns", app="Music", dur=214, pos=71)
send(cmd="agent", sid="demo-1", agent="claude", host="laptop", state="running", proj="owly",
     task="Add swipe to clear", msg="Editing ui.cpp", todo={"done": 2, "total": 4, "now": "Test on the device"})
send(cmd="agent", sid="demo-2", agent="codex", host="desktop", state="waiting", proj="site",
     task="Write the release notes", msg="Needs you")
time.sleep(8)                      # let the pop-ups go
say("page 0", 1.5)
png("home-busy", shot())
page(3, "agents")
page(2, "inbox")
page(4, "music")

say("demo", 1)
page(7, "pet")
page(9, "settings")
say("page 0", 1)
say("friend Pip 1", 2.0)           # a made-up owl arrives; the greeting closes by itself
png("meet", shot())
time.sleep(9)
say("friends forget", 1)
say("page 0", 1)                  # wakes the screen
say("welcome", 2.5)                # first-time setup, as a new owner sees it
png("setup", shot())
say("touch 56 210", 1.5)           # Skip
say("saver 5", 2)                  # the night owl
faces = []
for name, mood in MOODS.items():
    say(f"owl {mood}", 0.2)
    time.sleep(SETTLE.get(name, 0.5))
    faces.append(half(shot()[34:184]))
    say("saver 5", 1.0)
while len(faces) % 4:
    faces.append([bytes(len(faces[0][0]))] * len(faces[0]))
sheet = []
for i in range(0, len(faces), 4):
    sheet += [b"".join(parts) for parts in zip(*faces[i:i + 4])]
png("owl", sheet)
say("page 0", 1)
print("Done. Restart Owly to get Bluetooth and your messages back.")
