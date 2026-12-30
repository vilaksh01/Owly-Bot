#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Try an Owly app on your computer, with no Owly.

    pip install -r tools/requirements.txt
    python3 tools/simulate.py examples/03-move.lua           opens it in your browser
    python3 tools/simulate.py examples/*.lua --check         runs each for a moment, reports errors

The mouse is your finger, the arrow keys tilt, and saving the file starts it again. It is a stand-in
for the screen and the calls, not for the hardware: try the finished app on an Owly too.
"""

import argparse
import http.server
import json
import sys
import threading
import time
import webbrowser
from pathlib import Path

try:
    from lupa.lua54 import LuaRuntime
except ImportError:
    sys.exit("The simulator needs one package: pip install -r tools/requirements.txt")

WIDTH, HEIGHT = 320, 210
SIZES = {1: 12, 2: 18, 3: 24, 4: 40}
# Nothing of Python or of the computer is left within a program's reach.
REMOVED = ("python", "os", "io", "package", "require", "dofile", "loadfile", "load", "debug")


class Stopped(Exception):
    """The program is to end: another one runs now, or its check is over."""


def refuse(*_):
    """No program looks inside an object of Python's."""
    raise AttributeError("not allowed")


def colour(value, otherwise=0xFFFFFF):
    return "#%06x" % (int(otherwise if value is None else value) & 0xFFFFFF)


def number(value, otherwise=0):
    return max(-2000, min(2000, int(otherwise if value is None else value)))


class Owly:
    """One run of one program."""

    def __init__(self, check_frames=0):
        self.check_frames, self.frames = check_frames, 0
        self.stop = False
        self.began = self.shown = time.monotonic()
        self.lock = threading.Lock()
        self.drawn, self.pending, self.log = [], [], []
        self.touch_at, self.was_tapped, self.pressed = None, None, False
        self.tilt_to = (0.0, 0.0, 1.0)
        self.saved = {}

    def say(self, *words):
        line = "  ".join(str(w) for w in words)
        with self.lock:
            self.log = (self.log + [line])[-100:]
        if not self.check_frames:
            print(line, flush=True)

    def alive(self):
        if self.stop:
            raise Stopped

    def draw(self, *op):
        self.alive()
        if len(self.drawn) < 5000:
            self.drawn.append(op)

    def flip(self):
        self.alive()
        self.frames += 1
        with self.lock:
            # A cleared screen makes what was waiting to be shown irrelevant.
            if any(op[0] == "cls" for op in self.drawn):
                self.pending = []
            self.pending = (self.pending + self.drawn)[-20000:]
            self.drawn = []
        if self.check_frames:
            if self.frames == self.check_frames // 3:
                self.touch(160, 100, True)
            if self.frames == self.check_frames // 2:
                self.touch(200, 120, True)
                self.pressed, self.tilt_to = True, (0.4, -0.3, 0.9)
            if self.frames >= self.check_frames:
                raise Stopped
            return
        time.sleep(max(0.0, self.shown + 0.033 - time.monotonic()))
        self.shown = time.monotonic()

    def wait(self, ms=100):
        end = time.monotonic() + (0 if self.check_frames else number(ms, 100) / 1000)
        while True:
            self.alive()
            if time.monotonic() >= end:
                break
            time.sleep(0.02)
        if self.check_frames:  # a program that only waits still has to end
            self.frames += 1
            if self.frames >= self.check_frames:
                raise Stopped

    def touch(self, x, y, down):
        if down and self.touch_at is None:
            self.was_tapped = (x, y)
        self.touch_at = (x, y) if down else None

    def tapped(self):
        at, self.was_tapped = self.was_tapped, None
        return at

    def button(self):
        was, self.pressed = self.pressed, False
        return was

    def web(self, *_):
        self.say("(the simulator does not go online)")
        return (0, "")

    def calls(self):
        return {
            "cls": lambda c=None: self.draw("cls", colour(c, 0)),
            "fill": lambda x, y, w, h, c=None, r=0: self.draw(
                "fill", number(x), number(y), number(w), number(h), colour(c), number(r)
            ),
            "box": lambda x, y, w, h, c=None, r=0: self.draw(
                "box", number(x), number(y), number(w), number(h), colour(c), number(r)
            ),
            "disc": lambda x, y, r, c=None: self.draw("disc", number(x), number(y), number(r), colour(c)),
            "circle": lambda x, y, r, c=None: self.draw("circle", number(x), number(y), number(r), colour(c)),
            "line": lambda x, y, u, v, c=None, w=1: self.draw(
                "line", number(x), number(y), number(u), number(v), colour(c), number(w, 1)
            ),
            "tri": lambda a, b, c, d, e, f, k=None: self.draw("tri", *map(number, (a, b, c, d, e, f)), colour(k)),
            "text": lambda x, y, s, c=None, size=2, middle=False: self.draw(
                "text", number(x), number(y), str(s)[:200], colour(c), SIZES.get(number(size, 2), 18), bool(middle)
            ),
            "flip": self.flip,
            "wait": self.wait,
            "touch": lambda: self.touch_at,
            "tapped": self.tapped,
            "button": self.button,
            "awake": lambda: None,
            "tilt": lambda: self.tilt_to,
            "millis": lambda: int((time.monotonic() - self.began) * 1000),
            "time": lambda: time.strftime("%H:%M"),
            "battery": lambda: 80,
            "online": lambda: False,
            "get": self.web,
            "post": self.web,
            "read": lambda name: self.saved.get(str(name)),
            "write": lambda name, text: self.saved.update({str(name): str(text)}) or True,
            "show": lambda title, text="": self.say("show:", title, text),
            "note": lambda title, text="": self.say("note:", title, text),
            "tone": lambda hz=880, ms=120: self.say("tone:", int(hz), "Hz"),
            "buzz": lambda ms=80: self.say("buzz"),
            "light": lambda c=0, ms=1000: self.say("light:", colour(c)),
            "media": lambda key="play": self.say("media:", key),
            "clipboard": lambda text: self.say("clipboard:", text),
            "action": lambda name: self.say("action:", name),
        }

    def run(self, path):
        """ "" when the program ended well, or what went wrong."""
        lua = LuaRuntime(
            register_eval=False,
            register_builtins=False,
            unpack_returned_tuples=True,
            attribute_filter=refuse,
            max_memory=16 * 1024 * 1024,
        )
        g = lua.globals()
        lua.eval(
            "function(stopping) debug.sethook(function() if stopping() then error('stopped', 0) end end, '', 2000) end"
        )(lambda: self.stop)
        load = g.load
        for name in REMOVED:
            g[name] = None
        g["print"] = self.say
        g["owly"] = lua.table_from(self.calls())
        try:
            chunk = load(Path(path).read_text(encoding="utf-8"), "=" + Path(path).name, "t")
            if isinstance(chunk, tuple):
                return str(chunk[1])
            chunk()
        except Stopped:
            return ""
        except Exception as error:  # whatever the program did, say so and carry on
            if self.stop:
                return ""
            return str(error).split("\nstack traceback")[0] or "ran out of memory"
        return ""


PAGE = Path(__file__).with_suffix(".html")


class Player:
    """Runs the file, and runs it again when it changes."""

    def __init__(self, path):
        self.path, self.run, self.owly, self.again = Path(path), 0, Owly(), True
        threading.Thread(target=self.watch, daemon=True).start()

    def watch(self):
        seen = None
        while True:
            try:
                stamp = self.path.stat().st_mtime_ns
            except OSError:
                stamp = seen
            if stamp != seen or self.again:
                seen, self.again = stamp, False
                self.owly.stop = True
                self.owly, self.run = Owly(), self.run + 1
                threading.Thread(target=self.play, args=(self.owly,), daemon=True).start()
            time.sleep(0.3)

    def play(self, owly):
        problem = owly.run(self.path)
        if not owly.stop:
            owly.say(problem or "Finished")


def serve(path, port):
    player = Player(path)

    class Handler(http.server.BaseHTTPRequestHandler):
        def reply(self, body, kind):
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            if self.path != "/frame":
                self.reply(PAGE.read_bytes(), "text/html; charset=utf-8")
                return
            owly = player.owly
            with owly.lock:
                ops, owly.pending = owly.pending, []
                log = "\n".join(owly.log)
            self.reply(json.dumps({"run": player.run, "ops": ops, "log": log}).encode(), "application/json")

        def do_POST(self):
            try:
                sent = json.loads(self.rfile.read(min(int(self.headers.get("Content-Length", 0)), 1000)))
                owly = player.owly
                if "touch" in sent:
                    owly.touch(int(sent["touch"][0]), int(sent["touch"][1]), bool(sent["down"]))
                if "tilt" in sent:
                    owly.tilt_to = (float(sent["tilt"][0]), float(sent["tilt"][1]), 1.0)
                owly.pressed = owly.pressed or bool(sent.get("button"))
                player.again = player.again or bool(sent.get("again"))
            except (ValueError, KeyError, TypeError, IndexError):
                pass
            self.reply(b"ok", "text/plain")

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler)  # this computer only
    address = f"http://127.0.0.1:{server.server_address[1]}/"
    print(f"{Path(path).name} is running at {address}  (Ctrl-C to stop)")
    webbrowser.open(address)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


def problem_with(path, frames):
    """Runs one app for that many frames. Returns what went wrong, or ""."""
    owly, result = Owly(check_frames=frames), []
    worker = threading.Thread(target=lambda: result.append(owly.run(path)), daemon=True)
    worker.start()
    worker.join(10)
    if worker.is_alive():
        owly.stop = True
        worker.join(2)
        return "did not finish a frame within 10 seconds"
    return result[0] if result else "stopped unexpectedly"


def check(paths, frames=90):
    failed = 0
    for path in paths:
        problem = problem_with(path, frames)
        print(("ok    " if not problem else "FAIL  ") + str(path) + (f"  {problem}" if problem else ""))
        failed += bool(problem)
    return failed


def main():
    parser = argparse.ArgumentParser(description="Try an Owly app on your computer.")
    parser.add_argument("files", nargs="+")
    parser.add_argument("--check", action="store_true", help="run each briefly, without a window")
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    if args.check:
        sys.exit(1 if check(args.files) else 0)
    if len(args.files) != 1:
        parser.error("give one file, or use --check")
    serve(args.files[0], args.port)


if __name__ == "__main__":
    main()
