# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A page that is kept up to date has to look like the same page built from nothing.

Feeds the Agents page of the emulator random news from made-up agents. After each piece it reads the words and the
picture, has the page built again, and compares the two. Build the emulator first: python3 firmware/sim/build.py
    python3 test/updates_sim.py            (SEED=7 ROUNDS=300 to choose)
"""
import json, os, random, re, socket, subprocess, sys, tempfile, threading, time, urllib.request
from pathlib import Path

PROGRAM = Path(__file__).resolve().parent.parent / "firmware/sim/build/owly-sim"
SEED, ROUNDS = int(os.environ.get("SEED", "1")), int(os.environ.get("ROUNDS", "120"))
if not PROGRAM.exists():
    sys.exit("build the emulator first: python3 firmware/sim/build.py")
with socket.socket() as s:
    s.bind(("127.0.0.1", 0))
    PORT = s.getsockname()[1]
card = tempfile.mkdtemp(prefix="owly-updates-")
sim = subprocess.Popen([str(PROGRAM)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       env={**os.environ, "OWLY_SIM_CARD": card, "OWLY_SIM_PORT": str(PORT)})
said = []


def listen():
    for line in sim.stdout:
        said.append(line.decode("utf-8", "replace").rstrip())


threading.Thread(target=listen, daemon=True).start()


def fetch(path, body=None):
    request = urllib.request.Request(f"http://127.0.0.1:{PORT}{path}", body, {"X-Owly": "1"})
    return urllib.request.urlopen(request, timeout=5).read()


def say(line, until=None, limit=3.0):
    start = len(said)
    fetch("/console", line.encode())
    end = time.time() + limit
    while until and time.time() < end:
        if any(until in heard for heard in said[start:]):
            break
        time.sleep(0.004)
    return said[start:]


def look(mask):
    """The words and where they are, without running times, and the picture without what moves by itself."""
    words = [w for w in say("texts", "text end") if w.startswith("text ") and not re.search(r" \d+:\d\d( [AP]M)?$", w)]
    frame = fetch("/frame")
    rows = [frame[y * 640 + mask * 2:y * 640 + 480] for y in range(32, 230)]  # running times at the right, the ring of light below
    return words, rows


WORDS = ["Reading files", "Ran the tests", "Edited settings.py", "", "Searched for theme", "Größe geändert", "Done 🎉",
         "A much longer line than there is room for on this small screen, so it has to be cut or moved", "npm test"]
KINDS = ["run", "read", "edit", "find", "ask", "done", "wait"]
rnd = random.Random(SEED)


def agent():
    news = {"cmd": "agent", "agent": rnd.choice(["claude", "claude", "codex"]), "sid": f"s{rnd.randrange(3)}", "host": "laptop",
            "acct": rnd.choice(["", "work"]), "proj": rnd.choice(["demo-app", "website"]),
            "state": rnd.choice(["running"] * 12 + ["waiting", "done", "failed", "limit", "idle"]), "msg": rnd.choice(WORDS)}
    if rnd.random() < .7: news["doing"] = rnd.choice(WORDS[:7])
    if rnd.random() < .3: news["todo"] = {"done": rnd.randrange(4), "of": rnd.choice([0, 4, 9])}
    if rnd.random() < .3: news["ctx"] = rnd.randrange(100)
    if rnd.random() < .2: news["reply"] = rnd.choice(WORDS)
    if rnd.random() < .1: news["task"] = rnd.choice(WORDS)
    return news


def changes(sid):
    flow = [[rnd.choice(KINDS), rnd.choice(WORDS), rnd.choice(WORDS), f"{i}m"] for i in range(rnd.choice([3, 8, 8, 8, 14]))]
    return {"cmd": "changes", "sid": sid, "files": rnd.randrange(3), "add": rnd.randrange(9), "del": 2, "branch": "main",
            "list": [["a.c", "edit", rnd.randrange(5), 2]], "flow": flow, "log": [["a1b2c3d", rnd.choice(WORDS), "1h", "main"]]}


problems, kept, built, inside = [], 0, 0, 0
try:
    for _ in range(100):
        try:
            fetch("/frame")
            break
        except OSError:
            time.sleep(0.1)
    time.sleep(3.5)  # the start picture
    say("touch 39 210"), time.sleep(0.6)
    say("demo"), time.sleep(0.3)
    for i in range(3):
        say(json.dumps({**agent(), "sid": f"s{i}", "state": "running"}))
    say("page 3"), time.sleep(0.5), say("trace on")
    opened = False
    for n in range(ROUNDS):
        if n % 20 == 19:  # into the first session, through its tabs, and out again
            if opened: say("page 3"), time.sleep(0.3)
            else: say("touch 160 80"), time.sleep(0.4)
            opened = not opened
        elif opened and n % 5 == 4:
            say(f"touch {rnd.choice([38, 38, 95, 174, 266])} 215"), time.sleep(0.4)
        news = agent() if not opened or rnd.random() < .5 else changes(f"s{rnd.randrange(3)}")
        heard = say(json.dumps(news), "update:", 0.5)
        how = [h for h in heard if h.startswith("update:")]
        kept += any("patched" in h for h in how)
        inside += opened and any("patched" in h for h in how)
        built += any("rebuilt" in h for h in how)
        say("hush"), time.sleep(0.03)
        for attempt in range(4):  # a second may tick, or a long line move, between the two looks
            before = look(40)
            say("rebuild", "update:", 1)
            after = look(40)
            if before == after: break
            if before[0] != after[0]: break
        moving = any(len(w) > 45 for w in after[0])  # a long line slides along by itself
        if before[0] != after[0] or (before[1] != after[1] and not moving):
            wrong = sorted(set(before[0]) ^ set(after[0])) or [f"row {y + 32}" for y in range(198) if before[1][y] != after[1][y]][:6]
            problems.append(f"round {n} {how[-1:]}: {wrong}\n    after {json.dumps(news)[:300]}")
finally:
    sim.kill()
print(f"seed {SEED}: {ROUNDS} pieces of news, {kept} kept up to date ({inside} in an open session), {built} built again, {len(problems)} differ")
print("\n".join(problems[:6]))
sys.exit(1 if problems or not inside else 0)
