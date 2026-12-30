# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The emulator (firmware/sim) as an object: start one, type on its console, and look at its screen.

    with Emulator() as owly:
        owly.say("page 3")
        owly.picture().show()

Build it first: python3 firmware/sim/build.py
"""

import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
from pathlib import Path

from tools.device import HEIGHT, WIDTH, picture_of

PROGRAM = Path(__file__).resolve().parent.parent / "firmware/sim/build/owly-sim"
FRAME = WIDTH * HEIGHT * 2  # bytes of the screen; the colours of the ten lights follow


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Emulator:
    def __init__(self, apps=None):
        """apps: {name: text} of Lua apps on its card."""
        if not PROGRAM.exists():
            sys.exit("build the emulator first: python3 firmware/sim/build.py")
        self.apps = apps or {}
        self.said = []  # every line of its console so far

    def __enter__(self):
        self.card = tempfile.TemporaryDirectory(prefix="owly-card-")
        folder = Path(self.card.name) / "owly/apps"
        folder.mkdir(parents=True)
        for name, text in self.apps.items():
            (folder / name).write_text(text, encoding="utf-8")
        port = free_port()
        self.address = f"http://127.0.0.1:{port}"
        self.process = subprocess.Popen(
            [str(PROGRAM)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            env={**os.environ, "OWLY_SIM_CARD": self.card.name, "OWLY_SIM_PORT": str(port)},
        )
        self.listener = threading.Thread(target=self.listen, daemon=True)
        self.listener.start()
        try:
            self.start()
        except BaseException:
            self.stop()  # `with` does not call __exit__ for what goes wrong in here
            raise
        return self

    def __exit__(self, *_):
        self.stop()

    def stop(self):
        self.process.kill()
        self.process.wait()
        self.listener.join()
        self.process.stdout.close()
        self.card.cleanup()

    def listen(self):
        for line in self.process.stdout:
            self.said.append(line.decode("utf-8", "replace").rstrip())

    def start(self):
        """Wait for its screen, and pass the welcome of a new Owly."""
        end = time.monotonic() + 10
        while True:
            try:
                self.ask("/frame")
                break
            except OSError:
                if self.process.poll() is not None or time.monotonic() > end:
                    raise RuntimeError("the emulator did not start:\n" + "\n".join(self.said[-20:])) from None
                time.sleep(0.1)
        time.sleep(4)  # the start picture
        self.say("touch 39 210")  # Skip
        time.sleep(1)

    def ask(self, path, body=None):
        request = urllib.request.Request(self.address + path, body, {"X-Owly": "1"})
        with urllib.request.urlopen(request, timeout=5) as reply:
            return reply.read()

    def say(self, line, until=None, limit=3.0):
        """Type a command, or a message as a dict. Returns what it said, up to a line with `until` in it."""
        start = len(self.said)
        self.ask("/console", (line if isinstance(line, str) else json.dumps(line)).encode())
        end = time.monotonic() + limit
        while until and time.monotonic() < end and not any(until in line for line in self.said[start:]):
            time.sleep(0.004)
        return self.said[start:]

    def frame(self):
        return self.ask("/frame")

    def picture(self):
        return picture_of(self.frame())

    def record(self, seconds, step):
        """Frames at an even pace."""
        began = time.monotonic()
        for i in range(int(seconds / step)):
            time.sleep(max(0, began + i * step - time.monotonic()))
            yield self.frame()
