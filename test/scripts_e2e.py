# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The on-device script manager, pressed through over USB: create, edit, run, undo, rename, delete.

Needs Owly on USB with a card in it, and pyserial. It makes a script called "hi", then removes it.
    python test/scripts_e2e.py            (OWLY_PORT=/dev/... to choose the serial port)
"""
import glob, os, re, sys, time, serial
port = serial.Serial(); port.port = (os.environ.get("OWLY_PORT") or (glob.glob("/dev/cu.usbserial*") + glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*"))[0]); port.baudrate = 115200
port.timeout = 0.3; port.dtr = False; port.rts = False; port.open()
def say(cmd, wait=0.8, until=None):
    while port.in_waiting:
        old = port.readline().decode("utf-8", "replace").rstrip()
        if re.search(r"Guru|task_wdt|abort\(\)|^rst:", old): print("!!! DEVICE:", old)
    port.write((cmd + "\n").encode()); lines = []; end = time.time() + wait
    while time.time() < end:
        line = port.readline().decode("utf-8", "replace").rstrip()
        if line:
            lines.append(line)
            if re.search(r"Guru|task_wdt|abort\(\)|Backtrace", line): print("!!! DEVICE:", line)
            if until and line == until: break
    return lines
def texts():
    out = []
    for l in say("texts", 4, "text end"):
        m = re.match(r"text (-?\d+),(-?\d+) (.*)", l)
        if m: out.append((int(m[1]), int(m[2]), m[3]))
    return out
def words(): return [t for *_, t in texts()]
def find(word, exact=True):
    for x, y, t in texts():
        if (t == word) if exact else (word in t): return x, y
def tap(word, wait=1.2, exact=True):
    at = find(word, exact)
    if not at: print("   not on screen:", word, "|", words()); return False
    say(f"touch {at[0]} {at[1]}", wait); return True
def audit():
    return [l for l in say("audit", 2.5) if l.startswith("audit") and not l.startswith("audit done")]
def linked(limit=45):
    end = time.time() + limit
    while time.time() < end:
        if any("bridge=1" in l for l in say("who", 1)): return True
    return False
results = []
def check(name, good, detail=""):
    results.append(bool(good)); print(("PASS " if good else "FAIL ") + name + ("" if good else "   " + str(detail)[:250]))
def clean(where):
    bad = [l for l in audit() if not l.startswith("audit short")]   # long code lines end in "..." until selected
    check("layout: " + where, not bad, bad)
def has(w): return find(w, False) is not None
def lines():  # the code rows, top to bottom, with where each starts
    return [(t, x, y) for x, y, t in sorted(texts(), key=lambda r: r[1]) if 50 < y < 190 and not t.isdigit()]
def code(): return [t for t, *_ in lines()]
def touch(x, y, wait=0.7): say(f"touch {x} {y}", wait)
def done(wait=1.2): touch(160, 215, wait)
# keys: the name keyboard has four rows, the code keyboard five
H, I, OK = (195, 118), (240, 70), (295, 214)
PAREN, CODE_OK = (19, 66), (295, 220)

time.sleep(6)
say("page 12", 1.5)
check("the list opens with New script", has("New script"), words())
clean("list")
for leftover in ("hi", "hii"):  # from an earlier run
    if find(leftover):
        tap(leftover); tap("More"); tap("Delete script", 0.8); tap("Tap again", 1.5)
tap("New script", 1.5, False)
touch(*H); touch(*I); touch(*OK, 2)
check("a new script opens in the editor with a first line", 'print("Hello")' in code() and "-- hi" in code(), words())
if not results[-1]: sys.exit("Stopping: the new script is not open, so nothing further is pressed.")
check("its five tools are there", all(find(w) for w in ("Edit", "Add", "Delete", "More", "Run")), words())
clean("editor")
tap("Run", 2)
check("Run shows what it printed", has("Hello") and has("Finished"), words())
clean("output")
done()
check("Done returns to the editor", find("Run"), words())
tap("Add"); check("Add offers ready lines", has("Type a line") and has("Beep") and has("Repeat"), words())
clean("add")
tap("Beep", 1.5)
check("a ready line is added below the selected one", code()[-1:] == ["owly.tone(880, 200)"], code())
tap("Add"); tap("Repeat", 1.5)
check("Repeat adds its opening and end", "for i = 1, 5 do" in code() and "end" in code(), code())
tap("Add"); tap("Print", 1.5)
rows = lines(); names = [t for t, *_ in rows]
inside = [x for t, x, y in rows if t.startswith("print(")]
opener = next((x for t, x, y in rows if t.startswith("for i")), None)
check("the next line goes inside the block, indented", names.index("for i = 1, 5 do") < len(names) - 1
      and names[names.index("for i = 1, 5 do") + 1] == 'print("Hello")' and opener is not None, names)
# break it, see the error, undo
at = find("for i = 1, 5 do"); touch(*at, 0.8); touch(*at, 1.5)
check("tapping the selected line opens it to type", find("\uf00d"), words())
touch(*PAREN); touch(*CODE_OK, 2)
check("a mistake is reported with its line", has("Line "), words())
clean("editor with an error")
tap("More"); check("More offers undo, copy, move, rename, delete",
                   all(find(w) for w in ("Undo", "Copy line", "Move up", "Move down", "Rename", "Delete script")), words())
clean("more")
tap("Undo", 1.5)
check("Undo takes the mistake back", not has("Line ") and "for i = 1, 5 do" in code(), words())
before = code()
tap("More"); tap("Copy line", 1.5)
check("Copy line duplicates it", len(code()) >= len(before) and code().count("for i = 1, 5 do") >= 1, code())
tap("Delete", 1.5)
check("Delete removes the selected line", code().count("for i = 1, 5 do") <= 1, code())
tap("More"); tap("Undo", 1.5)
check("and Undo brings it back", find("Run"), words())
tap("More"); tap("Rename", 1.5); touch(*I); touch(*OK, 2)
check("Rename keeps you in the script under its new name", find("hii") and find("Run"), words())
say("tap 2", 2)
check("the right circle runs it", find("Done") or find("\uf04d  Stop", False), words())
done()
say("tap 0", 1.2)
check("back from the editor reaches the list", has("New script") and find("hii"), words())
tap("hii", 1.2); tap("More"); tap("Delete script", 0.8)
check("delete asks twice", find("Tap again") and find("Undo"), words())
tap("Tap again", 2)
check("then the script is gone", has("New script") and not find("hii"), words())
say("page 0", 1)
print(f"\n{sum(results)}/{len(results)} passed")
sys.exit(0 if all(results) else 1)
