# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What several tests share. Import it first: it makes the bridge and tools/ importable."""

import asyncio
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BRIDGE = ROOT / "bridge"
sys.path[:0] = [str(BRIDGE), str(ROOT)]

from owly_bridge.service.daemon import Daemon


class FolderCase(unittest.TestCase):
    """A test with an empty folder of its own, as self.folder."""

    def setUp(self):
        super().setUp()
        kept = tempfile.TemporaryDirectory()
        self.addCleanup(kept.cleanup)
        self.folder = Path(kept.name)


class DaemonCase(unittest.IsolatedAsyncioTestCase):
    """A daemon with a list in place of the device: what was sent is in self.wire, and hear() is the device speaking."""

    def setUp(self):
        super().setUp()
        kept = tempfile.TemporaryDirectory()
        self.addCleanup(kept.cleanup)
        self.folder = Path(kept.name)
        self.wire = []
        self.daemon = Daemon()

        async def write(data):
            self.wire.append(json.loads(data))
            self.on_sent(self.wire[-1])

        self.daemon.link.write = write

    def on_sent(self, message):
        """For a test in which the device answers."""

    def hear(self, **message):
        self.daemon.link.feed(json.dumps(message).encode() + b"\n")

    async def listen(self):
        """Open the local port, on any free number, for hook()."""
        server = await asyncio.start_server(self.daemon.on_local, "127.0.0.1", 0, limit=1 << 20)
        self.addAsyncCleanup(server.wait_closed)
        self.addCleanup(server.close)
        self.port = server.sockets[0].getsockname()[1]

    async def hook(self, event, wait=30, **data):
        """Run the real hook command, as Claude Code does. Returns what it printed, or None."""
        said = {"hook_event_name": event, "session_id": "s1", "cwd": "/x/p", **data}
        env = {**os.environ, "OWLY_PORT": str(self.port), "PYTHONIOENCODING": "cp1252"}  # not UTF-8, as on Windows
        process = await asyncio.create_subprocess_exec(
            sys.executable,
            str(BRIDGE / "owly.py"),
            "hook",
            "claude",
            "--account",
            "t",
            "--wait",
            str(wait),
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            env=env,
        )
        out, _ = await process.communicate(json.dumps(said, ensure_ascii=False).encode("utf-8"))
        await asyncio.sleep(0.1)  # the hook does not wait for the daemon to pass its news on
        return json.loads(out) if out.strip() else None


def write_lines(path, *records):
    """A transcript as Claude Code writes it: one JSON record a line. Text goes in as it is."""
    lines = (record if isinstance(record, str) else json.dumps(record) for record in records)
    Path(path).write_text("\n".join(lines) + "\n", encoding="utf-8")
    return Path(path)
