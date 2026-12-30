# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A page that is kept up to date has to look like the same page built from nothing.

    python3 -m unittest discover -s test/emulator       (SEED=7 ROUNDS=300 to choose)

Feeds the pages of the emulator random news from made-up agents, messages, songs and weather. After each piece it reads
the words and the picture, has the page built again, and compares the two. Each page has an emulator of its own, all at
once. Build the emulator first: python3 firmware/sim/build.py
"""

import json
import os
import random
import re
import sys
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.device import WIDTH
from tools.emulator import Emulator

SEED, ROUNDS = int(os.environ.get("SEED", "1")), int(os.environ.get("ROUNDS", "120"))
WORDS = [
    "Reading files",
    "Ran the tests",
    "Edited settings.py",
    "",
    "Searched for theme",
    "Größe geändert",
    "Done 🎉",
    "A much longer line than there is room for on this small screen, so it has to be cut or moved",
    "npm test",
]
KINDS = ["run", "read", "edit", "find", "ask", "done", "wait"]
CLOCK = re.compile(r" -?\d+:\d\d( [AP]M)?$")
HEADER = (130, 12, 308, 28)
BODY = (12, 32, 308, 228)


class News:
    """Made-up messages, the same ones for the same seed."""

    def __init__(self, seed):
        self.random = random.Random(seed)
        self.sky = dict.fromkeys(["t", "hi", "lo", "code", "rain", "wind", "day"], 0)
        self.themes = [1, 2]

    def one_of(self, *choices):
        return self.random.choice(choices)

    def sometimes(self, chance, **fields):
        return fields if self.random.random() < chance else {}

    def words(self):
        return self.random.choice(WORDS)

    def agent(self, **fixed):
        below = self.random.randrange
        return {
            "cmd": "agent",
            "agent": self.one_of("claude", "claude", "codex"),
            "sid": f"s{below(3)}",
            "host": "laptop",
            "acct": self.one_of("", "work"),
            "proj": self.one_of("demo-app", "website"),
            "state": self.one_of(*["running"] * 12, "waiting", "done", "failed", "limit", "idle"),
            "msg": self.words(),
            **self.sometimes(0.7, doing=self.random.choice(WORDS[:7])),
            **self.sometimes(0.3, todo={"done": below(4), "of": self.one_of(0, 4, 9)}),
            **self.sometimes(0.3, ctx=below(100)),
            **self.sometimes(0.2, reply=self.words()),
            **self.sometimes(0.1, task=self.words()),
            **fixed,
        }

    def changes(self):
        below = self.random.randrange
        flow = [
            [self.random.choice(KINDS), self.words(), self.words(), f"{i}m"] for i in range(self.one_of(3, 8, 8, 8, 14))
        ]
        return {
            "cmd": "changes",
            "sid": f"s{below(3)}",
            "files": below(3),
            "add": below(9),
            "del": 2,
            "branch": "main",
            "list": [["a.c", "edit", below(5), 2]],
            "flow": flow,
            "log": [["a1b2c3d", self.words(), "1h", "main"]],
        }

    def message(self):
        return {
            "cmd": "note",
            "app": self.one_of("Chat", "Mail"),
            "title": self.random.choice(WORDS[:7]) or "Hi",
            "body": self.words(),
        }

    def song(self):
        below = self.random.randrange
        modes = self.one_of({}, {"rep": 0, "shuf": 0}, {"rep": below(3), "shuf": below(2)})
        return {
            "cmd": "np",
            "artist": self.one_of("", "Somebody", "Somebody else"),
            "app": "Player",
            "title": self.one_of("", "First song", "Größe", "A song with a name far too long for the line it is on"),
            "playing": self.random.random() < 0.6,
            "dur": self.one_of(0, 200, 200, 3000),
            "pos": below(150),
            **modes,
        }

    def weather(self):
        sky = self.sky
        if not sky["t"] and self.random.random() < 0.2:
            return {"cmd": "place", "name": self.one_of("Oslo", "Lima"), "lat": self.one_of(59.9, -12.0), "lon": 10.7}
        sky[self.one_of(*sky)] = self.random.randrange(2)  # one thing at a time, so that each has to be noticed
        return {
            "cmd": "weather",
            "t": sky["t"] * 90,
            "hi": 10 + sky["hi"],
            "lo": 3 + sky["lo"],
            "code": sky["code"] * 61,
            "rain": sky["rain"] * 10,
            "wind": 11 + sky["wind"],
            "day": sky["day"],
        }

    def computer(self):
        below = self.random.randrange
        return {
            "cmd": "pc",
            "host": "studio",
            "cpu": self.one_of(below(40), 90, 90, 100),
            "mem": 40 + below(60),
            **self.sometimes(0.8, bat=below(101), chg=below(2)),
        }

    def limits(self):
        below = self.random.randrange
        who = self.one_of(("claude", "work"), ("claude", "home"), ("codex", "default"))
        return {"cmd": "usage", "agent": who[0], "acct": who[1], "h5": below(101), "d7": below(101), "h5in": 9000}

    def usage(self):
        return {"cmd": "usage", "agent": "claude", "h5": 30, "d7": 20, "tok": self.random.randrange(4) * 50000}

    def any(self, kinds):
        """What to send: a message, or now and then a console command that changes the theme, as when evening comes."""
        chance = self.random.random()
        if chance < 0.06:
            self.themes.reverse()
            return f"theme {self.themes[0]}"
        return self.song() if chance < 0.1 else getattr(self, self.one_of("agent", *kinds))()


class Page:
    """One page: how to get to it, what news it shows, and which parts of it hold still.

    What moves by itself is left out: the owl, the record, running times and the ring of light round the edge.
    """

    def __init__(self, number, news=(), still=(BODY,), first=(), inside=None):
        self.number, self.news, self.still, self.first = number, news, still, first
        self.inside = inside  # rows to press to open one of its entries


PAGES = {
    "home": Page(0, ("message", "song"), ((12, 34, 206, 128), (60, 134, 306, 172), (12, 178, 308, 228))),
    "apps": Page(1, ("message",), first=("grid",)),
    "inbox": Page(2, ("message",), inside=(80,)),
    "agents": Page(3, still=((40, 32, 240, 230),), inside=(80,)),
    "playing": Page(
        4,
        ("song",) * 3,
        ((30, 74, 34, 78), (112, 32, 308, 122), (12, 124, 48, 137), (264, 124, 308, 137), (12, 168, 308, 228)),
    ),
    "weather": Page(19, ("weather", "weather")),
    "computer": Page(22, ("computer",) * 4 + ("limits",)),
    "cards": Page(20, ("usage", "usage"), first=("card add 4", "card test"), inside=(60, 110, 160)),  # 4: tokens used
}


class Comparison:
    """Sends the news to one page, and compares after each."""

    def __init__(self, name):
        self.name, self.page, self.news = name, PAGES[name], News(SEED)
        self.kept = self.kept_inside = self.built = self.moving = 0
        self.problems, self.opened, self.music = [], False, False

    def run(self):
        with Emulator() as self.owly:
            self.owly.say("demo")
            time.sleep(0.3)
            if self.name == "agents":
                for i in range(3):
                    self.owly.say(self.news.agent(sid=f"s{i}", state="running"))
            for command in (*self.page.first, f"page {self.page.number}"):
                self.owly.say(command)
            time.sleep(0.5)
            self.owly.say("trace on")
            for n in range(ROUNDS):
                self.walk(n)
                self.round(n)
        print(
            f"{self.name:8} seed {SEED}: {ROUNDS} rounds, {self.kept} kept up to date, {self.built} built again, "
            f"{self.moving} moving, {len(self.problems)} differ",
            flush=True,
        )
        return self

    def walk(self, n):
        """Into one of its entries now and then, and out again."""
        if self.page.inside and n % 20 == 19:
            y = self.news.one_of(*self.page.inside)
            self.owly.say(f"page {self.page.number}" if self.opened else f"touch 160 {y}")
            self.opened = not self.opened
        elif self.name == "agents" and self.opened and n % 5 == 4:
            self.owly.say(f"touch {self.news.one_of(38, 38, 95, 174, 266)} 215")  # a tab
        else:
            return
        time.sleep(0.4)

    def round(self, n):
        inside_agent = self.name == "agents" and self.opened
        news = self.news.changes() if inside_agent and self.news.one_of(True, False) else self.news.any(self.page.news)
        if isinstance(news, dict) and news["cmd"] == "np":
            self.music = news["playing"] and news["title"] != ""
        how = [line for line in self.owly.say(news, "update:", 0.5) if line.startswith("update:")]
        patched = any("patched" in line for line in how)
        self.kept += patched
        self.kept_inside += patched and self.opened
        self.built += any("rebuilt" in line for line in how)
        self.owly.say("hush")
        time.sleep(0.03)
        before, after = self.look(), self.rebuilt()
        if before[:2] == after[:2]:
            return
        again = self.rebuilt()
        if after[:2] != again[:2] or before[2] != again[2]:  # it moves by itself, such as a long line or the clock
            self.moving += 1
            return
        rows = [f"row {i}" for i, (old, new) in enumerate(zip(before[1], after[1])) if old != new]
        wrong = sorted(set(before[0]) ^ set(after[0])) or rows[:6]
        self.problems.append(f"round {n} {how[-1:]}: {wrong}\n    after {json.dumps(news)[:300]}")

    def rebuilt(self):
        self.owly.say("rebuild", "update:", 1)
        return self.look()

    def look(self):
        """The words and where they are, the parts of the picture that hold still, and the clock."""
        said = [line for line in self.owly.say("texts", "text end") if line.startswith("text ")]
        clock = [line for line in said if CLOCK.search(line) and int(re.match(r"text -?\d+,(-?\d+)", line)[1]) < 28]
        words = [line for line in said if not CLOCK.search(line)]
        frame = self.owly.frame()
        parts = (*self.page.still, *(() if self.music else (HEADER,)))  # its bars dance while music plays
        rows = [frame[(y * WIDTH + x1) * 2 : (y * WIDTH + x2) * 2] for x1, y1, x2, y2 in parts for y in range(y1, y2)]
        return words, rows, clock


class Updates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with ThreadPoolExecutor(len(PAGES)) as pool:
            cls.done = dict(zip(PAGES, pool.map(lambda name: Comparison(name).run(), PAGES)))

    def test_a_page_kept_up_to_date_looks_like_a_new_one(self):
        for name, done in self.done.items():
            with self.subTest(name):
                self.assertEqual(done.problems[:4], [])

    def test_pages_are_kept_and_not_built_again(self):
        for name, done in self.done.items():
            with self.subTest(name):
                self.assertGreater(done.kept, 0)
        self.assertGreater(self.done["agents"].kept_inside, 0)


if __name__ == "__main__":
    unittest.main()
