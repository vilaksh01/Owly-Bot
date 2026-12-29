# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A page that is kept up to date has to look like the same page built from nothing.

Feeds the pages of the emulator random news from made-up agents, messages, songs and weather. After each piece it reads the
words and the picture, has the page built again, and compares the two. Each page has an emulator of its own, all at once.
Build the emulator first: python3 firmware/sim/build.py
    python3 test/updates_sim.py            (PAGE=home for one, SEED=7 ROUNDS=300 to choose)
"""
import json, os, random, re, socket, subprocess, sys, tempfile, threading, time, urllib.request
from pathlib import Path

PROGRAM = Path(__file__).resolve().parent.parent / "firmware/sim/build/owly-sim"
SEED, ROUNDS = int(os.environ.get("SEED", "1")), int(os.environ.get("ROUNDS", "120"))
if not PROGRAM.exists():
    sys.exit("build the emulator first: python3 firmware/sim/build.py")
PAGES = {"home": 0, "apps": 1, "inbox": 2, "agents": 3, "playing": 4, "weather": 19, "cards": 20}
PAGE = os.environ.get("PAGE")
if not PAGE:  # one emulator for each
    runs = [subprocess.Popen([sys.executable, __file__], env={**os.environ, "PAGE": name}) for name in PAGES]
    sys.exit(max(run.wait() for run in runs))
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


# What to compare, as x1, y1, x2, y2: all but what moves by itself (the owl, the record, running times) and the ring of
# light round the edge.
WHERE = {
    "home": [(12, 34, 206, 128), (60, 134, 306, 172), (12, 178, 308, 228)],
    "agents": [(40, 32, 240, 230)],
    "playing": [(30, 74, 34, 78), (112, 32, 308, 122), (12, 124, 48, 137), (264, 124, 308, 137), (12, 168, 308, 228)],
}.get(PAGE, [(12, 32, 308, 228)])
music, clock = False, []


def look():
    """The words and where they are, without running times, and the parts of the picture that hold still."""
    said_now = [w for w in say("texts", "text end") if w.startswith("text ")]
    times = re.compile(r" -?\d+:\d\d( [AP]M)?$")
    global clock
    clock = [times.search(w)[0] for w in said_now if times.search(w) and int(re.match(r"text -?\d+,(-?\d+)", w)[1]) < 28]
    words = [w for w in said_now if not times.search(w)]
    frame = fetch("/frame")
    parts = WHERE + ([] if music else [(130, 12, 308, 28)])  # the header has bars that dance while music plays
    return words, [frame[y * 640 + x1 * 2:y * 640 + x2 * 2] for x1, y1, x2, y2 in parts for y in range(y1, y2)]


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


def message():
    return {"cmd": "note", "app": rnd.choice(["Chat", "Mail"]), "title": rnd.choice(WORDS[:7]) or "Hi", "body": rnd.choice(WORDS)}


def song():
    return {"cmd": "np", "title": rnd.choice(["", "First song", "Größe", "A song with a name far too long for the line it is on"]),
            "artist": rnd.choice(["", "Somebody", "Somebody else"]), "app": "Player", "playing": rnd.random() < .6,
            "dur": rnd.choice([0, 200, 200, 3000]), "pos": rnd.randrange(150),
            **rnd.choice([{}, {"rep": 0, "shuf": 0}, {"rep": rnd.randrange(3), "shuf": rnd.randrange(2)}])}


sky = dict.fromkeys(["t", "hi", "lo", "code", "rain", "wind", "day"], 0)


def weather():
    if not sky["t"] and rnd.random() < .2: return {"cmd": "place", "name": rnd.choice(["Oslo", "Lima"]), "lat": rnd.choice([59.9, -12.0]), "lon": 10.7}
    sky[rnd.choice(list(sky))] = rnd.randrange(2)  # one thing at a time, so that each has to be noticed
    return {"cmd": "weather", "t": sky["t"] * 90, "hi": 10 + sky["hi"], "lo": 3 + sky["lo"], "code": sky["code"] * 61,
            "rain": sky["rain"] * 10, "wind": 11 + sky["wind"], "day": sky["day"]}


def usage():
    return {"cmd": "usage", "agent": "claude", "h5": 30, "d7": 20, "tok": rnd.randrange(4) * 50000}


OWN = {"home": [message, song], "inbox": [message], "apps": [message], "playing": [song, song, song], "weather": [weather, weather],
       "cards": [usage, usage]}


themes = [1, 2]


def news():
    """What to send, and whether it is a console command and not a message."""
    chance = rnd.random()
    if chance < .06:  # as when evening comes
        themes.reverse()
        return f"theme {themes[0]}"
    if chance < .1: return song()
    return rnd.choice([agent] + OWN.get(PAGE, []))()


problems, kept, built, inside, moving = [], 0, 0, 0, 0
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
    for i in range(3 if PAGE == "agents" else 0):
        say(json.dumps({**agent(), "sid": f"s{i}", "state": "running"}))
    if PAGE == "cards": say("card add 4"), say("card test")  # the first shows the tokens used
    if PAGE == "apps": say("grid")
    say(f"page {PAGES[PAGE]}"), time.sleep(0.5), say("trace on")
    opened = False
    for n in range(ROUNDS):
        if n % 20 == 19 and PAGE in ("agents", "inbox", "cards"):  # into one of them, and out again
            if opened: say(f"page {PAGES[PAGE]}"), time.sleep(0.3)
            else: say(f"touch 160 {rnd.choice([60, 110, 160]) if PAGE == 'cards' else 80}"), time.sleep(0.4)
            opened = not opened
        elif PAGE == "agents" and opened and n % 5 == 4:
            say(f"touch {rnd.choice([38, 38, 95, 174, 266])} 215"), time.sleep(0.4)
        sent = changes(f"s{rnd.randrange(3)}") if PAGE == "agents" and opened and rnd.random() < .5 else news()
        if isinstance(sent, dict) and sent["cmd"] == "np": music = sent["playing"] and sent["title"] != ""
        heard = say(sent if isinstance(sent, str) else json.dumps(sent), "update:", 0.5)
        how = [h for h in heard if h.startswith("update:")]
        kept += any("patched" in h for h in how)
        inside += opened and any("patched" in h for h in how)
        built += any("rebuilt" in h for h in how)
        say("hush"), time.sleep(0.03)
        before, minute = look(), clock
        say("rebuild", "update:", 1)
        after = look()
        if before != after:
            say("rebuild", "update:", 1)
            again = look()
            if after != again or minute != clock:  # it moves by itself, such as a long line or the clock: nothing can be said
                moving += 1
                continue
            wrong = sorted(set(before[0]) ^ set(after[0])) or [f"line {i}" for i, row in enumerate(before[1]) if row != after[1][i]][:6]
            problems.append(f"round {n} {how[-1:]}: {wrong}\n    after {json.dumps(sent)[:300]}")
finally:
    sim.kill()
print(f"{PAGE:8} seed {SEED}: {ROUNDS} pieces of news, {kept} kept up to date, {built} built again, {moving} moving, {len(problems)} differ"
      + "".join("\n" + p for p in problems[:4]), flush=True)
sys.exit(1 if problems or not kept or (PAGE == "agents" and not inside) else 0)
