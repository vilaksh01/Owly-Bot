# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The bridge replacing itself: with keys made here, never the real one."""

import asyncio
import functools
import hashlib
import http.server
import io
import os
import re
import secrets
import shutil
import socket
import subprocess
import sys
import threading
import time
import unittest
import zipfile
from types import SimpleNamespace
from unittest import mock

from support import ROOT, DaemonCase, FolderCase
import pack
from owly_bridge import update
from owly_bridge.service import watch
from tools import sign_firmware


def new_key():
    secret = secrets.randbelow(update.N - 1) + 1
    return secret, update.times(secret, update.G)


def sign(secret, data):
    k = secrets.randbelow(update.N - 1) + 1
    r = update.times(k, update.G)[0] % update.N
    s = pow(k, -1, update.N) * (int.from_bytes(hashlib.sha256(data).digest(), "big") + r * secret) % update.N
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


class Signature(unittest.TestCase):
    def setUp(self):
        self.secret, self.key = new_key()

    def test_the_one_who_signed(self):
        signature = sign(self.secret, b"hello")
        self.assertTrue(update.signed_by(self.key, b"hello", signature))
        self.assertFalse(update.signed_by(self.key, b"hallo", signature))
        self.assertFalse(update.signed_by(new_key()[1], b"hello", signature))
        for at in (0, 31, 32, 63):
            changed = bytearray(signature)
            changed[at] ^= 1
            self.assertFalse(update.signed_by(self.key, b"hello", bytes(changed)))

    def test_numbers_that_would_fool_a_careless_check(self):
        zero, n, one = bytes(32), update.N.to_bytes(32, "big"), (1).to_bytes(32, "big")
        for signature in (zero + zero, zero + one, one + zero, n + one, one + n, b"", one, one + one + one):
            self.assertFalse(update.signed_by(self.key, b"hello", signature))
        self.assertFalse(update.signed_by((1, 1), b"hello", sign(self.secret, b"hello")))  # not on the curve

    @unittest.skipIf(os.name == "nt" or not shutil.which("openssl"), "needs openssl on a Mac or Linux")
    def test_openssl_agrees(self):
        key = subprocess.run(
            ["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout"], capture_output=True, check=True
        ).stdout
        raw = sign_firmware.public_of(key)
        public = int.from_bytes(raw[:32], "big"), int.from_bytes(raw[32:], "big")
        for _ in range(8):
            note = sign_firmware.bridge_note(b"the program", 7, key)
            self.assertEqual(update.read_note(note, public), (7, hashlib.sha256(b"the program").hexdigest()))
        with self.assertRaises(ValueError):
            update.read_note(note)  # the real key did not sign this

    def test_the_key_is_the_one_in_the_firmware(self):
        self.assertEqual(b"".join(part.to_bytes(32, "big") for part in update.RELEASE_KEY), sign_firmware.release_key())


class Release(FolderCase):
    """A release to update from, and an owly.py of the first commit in time."""

    def setUp(self):
        super().setUp()
        self.secret, self.key = new_key()
        self.release = self.folder / "release"
        self.release.mkdir()
        self.file = self.folder / "in stalled" / "owly.py"  # a path with a space, as many are on Windows
        self.file.parent.mkdir()
        self.file.write_bytes(self.program(100))

        class Quiet(http.server.SimpleHTTPRequestHandler):
            def log_message(self, *args):
                pass

        server = http.server.ThreadingHTTPServer(
            ("127.0.0.1", 0), functools.partial(Quiet, directory=str(self.release))
        )
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.url = f"http://127.0.0.1:{server.server_port}"

    def program(self, built):
        """owly.py, trusting the key made here."""
        whole = pack.packed(built)
        start = whole.index(b"PK\3\4")
        made = io.BytesIO()
        made.write(whole[:start])
        with zipfile.ZipFile(io.BytesIO(whole)) as old, zipfile.ZipFile(made, "w") as new:
            for name in old.namelist():
                text = old.read(name).decode()
                if name == "owly_bridge/update.py":
                    text, found = re.subn(
                        r"RELEASE_KEY = \(\n.*?\n\)", f"RELEASE_KEY = {self.key}", text, flags=re.DOTALL
                    )
                    self.assertEqual(found, 1)
                new.writestr(name, text)
        return made.getvalue()

    def publish(self, built, program=None, secret=None):
        program = program or self.program(built)
        note = update.note_of(built, program)
        (self.release / "owly.py").write_bytes(program)
        (self.release / "owly.py.signed").write_bytes(
            (note + sign(secret or self.secret, note.encode()).hex() + "\n").encode()
        )
        return program

    def env(self, port=1):
        return {
            **os.environ,
            "OWLY_RELEASE_URL": self.url,
            "OWLY_PORT": str(port),
            "OWLY_UPDATE_OFF": str(self.folder / "off"),
            "PYTHONUNBUFFERED": "1",
        }

    def run_it(self, *args, port=1):
        done = subprocess.run(
            [sys.executable, str(self.file), *args],
            capture_output=True,
            text=True,
            env=self.env(port),
            timeout=60,
            check=False,
        )
        return done.stdout + done.stderr


class Updating(Release):
    def test_a_newer_one_takes_its_place(self):
        new = self.publish(200)
        self.assertIn("Updated.", self.run_it("update"))
        self.assertEqual(self.file.read_bytes(), new)
        self.assertEqual([path.name for path in self.file.parent.iterdir()], ["owly.py"])
        self.assertIn("newest", self.run_it("update"))

    def test_what_is_turned_down(self):
        before = self.file.read_bytes()
        broken = self.program(200).replace(b"PK\3\4", b"PK\3\5")

        def changed():
            self.publish(200)
            (self.release / "owly.py").write_bytes(self.program(200) + b"!")

        cases = {
            "newest": lambda: self.publish(99),  # an old one, given out again
            "not signed": lambda: self.publish(200, secret=new_key()[0]),
            "checksum": changed,
            "does not start": lambda: self.publish(200, broken),
            "Not updated": (self.release / "owly.py.signed").unlink,
        }
        for words, given in cases.items():
            with self.subTest(words):
                given()
                self.assertIn(words, self.run_it("update"))
                self.assertEqual(self.file.read_bytes(), before)
                self.assertEqual([path.name for path in self.file.parent.iterdir()], ["owly.py"])

    def test_the_one_that_runs_starts_again_as_the_new_one(self):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        new = self.publish(200)
        log = (self.folder / "log.txt").open("w+")
        self.addCleanup(log.close)
        # A device that is never there, so that it leaves the Owlys nearby alone.
        env = {**self.env(port), "OWLY_DEVICE": str(self.folder / "device.json")}
        (self.folder / "device.json").write_text('{"code": "0000"}')
        running = subprocess.Popen([sys.executable, str(self.file), "run"], stdout=log, stderr=log, env=env)
        self.addCleanup(self.stop, running)
        self.wait_for_port(port)
        self.assertIn("Updated.", self.run_it("update", port=port))
        self.assertEqual(self.file.read_bytes(), new)
        time.sleep(3)
        self.wait_for_port(port)
        self.assertIn("newest", self.run_it("update", port=port))  # said by the new one

    def wait_for_port(self, port):
        end = time.monotonic() + 30
        while time.monotonic() < end:
            with socket.socket() as knock:
                if knock.connect_ex(("127.0.0.1", port)) == 0:
                    return
            time.sleep(0.2)
        self.fail("the bridge is not running:\n" + (self.folder / "log.txt").read_text())

    def stop(self, running):
        running.kill()
        running.wait()
        if os.name == "nt":  # the new one is another process
            ours = f"$_.CommandLine -like '*{self.folder.name}*' -and $_.ProcessId -ne $PID"
            ask = f"Get-CimInstance Win32_Process | Where-Object {{ {ours} }} | "
            ask += "ForEach-Object { Stop-Process -Force -Id $_.ProcessId }"
            subprocess.run(["powershell", "-NoProfile", "-Command", ask], capture_output=True, check=False)
            time.sleep(1)


class Choosing(FolderCase):
    def test_a_copy_of_the_repository_is_left_alone(self):
        self.assertIsNone(update.packed())
        self.assertFalse(update.allowed())
        with self.assertRaisesRegex(ValueError, "git pull"):
            update.update()

    def test_it_can_be_switched_off(self):
        off = self.folder / "made" / "no-updates"
        with mock.patch.multiple(update, OFF_FILE=off, packed=lambda: ROOT / "owly.py", print=mock.Mock(), create=True):
            self.assertTrue(update.allowed())
            update.run_update(SimpleNamespace(off=True, on=False))
            self.assertFalse(update.allowed())
            update.run_update(SimpleNamespace(off=False, on=True))
            self.assertTrue(update.allowed())

    def test_the_time_of_the_commit_is_packed(self):
        with zipfile.ZipFile(io.BytesIO(pack.packed(1234))) as files:
            self.assertIn("\nBUILT = 1234 ", files.read("owly_bridge/update.py").decode())


class Telling(DaemonCase):
    async def test_a_failure_is_said_and_nothing_stops(self):
        with mock.patch("owly_bridge.service.daemon.update", side_effect=OSError("no network")):
            self.assertEqual(await self.daemon.update(), (False, "Not updated: no network"))

    async def test_a_failure_is_tried_again_sooner(self):
        waits = []

        async def sleep(seconds):
            waits.append(seconds)
            if len(waits) == 4:
                raise asyncio.CancelledError

        outcomes = [OSError("no network"), ValueError("half published"), False]
        with (
            mock.patch("owly_bridge.service.daemon.update", side_effect=outcomes),
            mock.patch.multiple(
                watch, allowed=lambda: True, asyncio=SimpleNamespace(sleep=sleep), print=mock.Mock(), create=True
            ),
            self.assertRaises(asyncio.CancelledError),
        ):
            await watch.newer(self.daemon)
        self.assertEqual(waits, [watch.UPDATE_FIRST, watch.UPDATE_RETRY, watch.UPDATE_RETRY, watch.UPDATE_EVERY])


if __name__ == "__main__":
    unittest.main()
