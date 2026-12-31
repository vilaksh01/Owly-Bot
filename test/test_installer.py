# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The installers, fetching from a release on this machine, and the one file they install."""

import functools
import hashlib
import http.server
import os
import shutil
import subprocess
import sys
import threading
import time
import unittest
from types import SimpleNamespace
from unittest import mock

from support import BRIDGE, FolderCase
import pack
from owly_bridge import autostart

STAND_IN = """#!/bin/sh
# In place of python3: makes a virtual environment whose python only prints what it was asked to do.
if [ "$1" = -m ] && [ "$2" = venv ]; then
  mkdir -p "$3/bin"; printf '#!/bin/sh\\necho "py $*"\\n' > "$3/bin/python"; chmod +x "$3/bin/python"
fi
"""


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


class ReleaseCase(FolderCase):
    """A test with a release to download, at self.url."""

    def setUp(self):
        super().setUp()
        self.program = pack.packed()
        self.release = self.folder / "release"
        self.release.mkdir()
        (self.release / "owly.py").write_bytes(self.program)
        (self.release / "owly.py.sha256").write_text(hashlib.sha256(self.program).hexdigest() + "  owly.py\n")
        self.server = http.server.ThreadingHTTPServer(
            ("127.0.0.1", 0), functools.partial(Quiet, directory=str(self.release))
        )
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.stop_server)
        self.url = f"http://127.0.0.1:{self.server.server_port}"

    def stop_server(self):
        self.server.shutdown()
        self.server.server_close()  # otherwise the port still accepts, and the download waits


@unittest.skipUnless(shutil.which("sh") and shutil.which("curl"), "needs sh and curl")
@unittest.skipIf(os.name == "nt", "for a Mac or Linux")
class MacAndLinux(ReleaseCase):
    def setUp(self):
        super().setUp()
        for name in ("home", "bin"):
            (self.folder / name).mkdir()
        (self.folder / "bin" / "python3").write_text(STAND_IN)
        (self.folder / "bin" / "python3").chmod(0o755)
        self.installed = self.folder / "home/.owly/bridge/owly.py"

    def install(self, script=None, path=()):
        """Run it with no terminal to ask on: piped in, as `curl ... | sh` does, or from a file."""
        env = {
            **os.environ,
            "HOME": str(self.folder / "home"),
            "OWLY_RELEASE_URL": self.url,
            "PATH": f"{self.folder / 'bin'}:{os.environ['PATH']}",
        }
        script = script or (BRIDGE / "install-mac-linux.sh").read_bytes()
        done = subprocess.run(
            ["sh", *path],
            input=script,
            cwd=self.folder,
            capture_output=True,
            env=env,
            start_new_session=True,
            check=False,
        )
        return done.returncode, (done.stdout + done.stderr).decode()

    def test_installs_from_the_release_and_starts(self):
        code, said = self.install()
        self.assertEqual(code, 0, said)
        self.assertEqual(self.installed.read_bytes(), self.program)
        self.assertIn("owly.py run", said)
        self.assertEqual(sorted(path.name for path in self.installed.parent.iterdir()), ["owly.py", "venv"])

    def test_a_download_that_does_not_match_changes_nothing(self):
        self.installed.parent.mkdir(parents=True)
        self.installed.write_text("the one before")
        (self.release / "owly.py").write_bytes(self.program + b"\n# changed\n")
        code, said = self.install()
        self.assertNotEqual(code, 0)
        self.assertIn("does not match", said)
        self.assertEqual(self.installed.read_text(), "the one before")
        self.assertEqual([path.name for path in self.installed.parent.iterdir()], ["owly.py"])

    def test_says_so_when_it_cannot_download(self):
        self.stop_server()
        code, said = self.install()
        self.assertNotEqual(code, 0)
        self.assertIn("Could not download", said)

    def test_a_script_cut_short_does_nothing(self):
        whole = (BRIDGE / "install-mac-linux.sh").read_bytes()
        self.install(whole[: -len(b"main\n")])
        self.assertFalse(self.installed.parent.exists())

    def test_from_an_owly(self):
        (self.release / "bridge").mkdir()
        (self.release / "bridge" / "owly.py").write_bytes(self.program)
        script = (BRIDGE / "install-mac-linux.sh").read_text()
        script = script.replace("__OWLY__", self.url[len("http://") :]).replace("__CODE__", "3A7F")
        code, said = self.install(script.encode())
        self.assertEqual(code, 0, said)
        self.assertEqual(self.installed.read_bytes(), self.program)
        self.assertIn("owly.py device 3A7F", said)

    def test_from_a_folder_with_the_program(self):
        shutil.copy(BRIDGE / "install-mac-linux.sh", self.folder / "install.sh")
        (self.folder / "owly.py").write_bytes(b"beside it")
        code, said = self.install(path=[str(self.folder / "install.sh")])
        self.assertEqual(code, 0, said)
        self.assertEqual(self.installed.read_bytes(), b"beside it")


@unittest.skipUnless(os.name == "nt" and os.environ.get("OWLY_TEST_INSTALL"), "installs for real: a CI job of its own")
class Windows(ReleaseCase):
    LIMIT = 150  # seconds, most of them for pip

    def install(self):
        """Run it to its end. Returns what it said."""
        script = self.folder / "install-owly.cmd"
        shutil.copy(BRIDGE / "install-windows.cmd", script)
        env = {
            **os.environ,
            "OWLY_RELEASE_URL": self.url,
            "LOCALAPPDATA": str(self.folder / "local"),
            "APPDATA": str(self.folder / "roaming"),
            "USERPROFILE": str(self.folder),
            "PYTHONUNBUFFERED": "1",
        }
        answers = self.folder / "answers.txt"
        answers.write_bytes(b"NN\r\n")  # no hooks, no start at sign-in
        log = self.folder / "log.txt"
        # Into a file: the bridge it starts keeps the output open.
        with log.open("wb") as out, answers.open("rb") as said:
            running = subprocess.Popen(["cmd", "/c", str(script)], stdin=said, stdout=out, stderr=out, env=env)
            try:
                running.wait(self.LIMIT)
            except subprocess.TimeoutExpired:
                subprocess.run(["taskkill", "/f", "/t", "/pid", str(running.pid)], capture_output=True, check=False)
                self.fail(f"it did not end by itself, after:\n{log.read_text(errors='replace')}")
        return log.read_text(errors="replace")

    def bridges(self):
        """The process ids of the bridges it has started."""
        ask = (
            f"Get-CimInstance Win32_Process | Where-Object {{ $_.CommandLine -like '*{self.folder.name}*owly.py*run*' "
        )
        ask += "-and $_.Name -like 'python*' } | ForEach-Object { $_.ProcessId }"
        done = subprocess.run(
            ["powershell", "-NoProfile", "-Command", ask], capture_output=True, text=True, check=False
        )
        return set(done.stdout.split())

    def test_installs_from_the_release(self):
        self.addCleanup(self.stop_what_it_started)
        said = self.install()
        self.assertIn("Done.", said)
        self.assertEqual((self.folder / "local/Owly/owly.py").read_bytes(), self.program, said)
        # What Windows says is playing, which needs the packages it installed. Nothing is, here.
        ask = "import asyncio, sys; sys.path.insert(0, sys.argv[1]); from owly_bridge.desk import media; "
        ask += "print(asyncio.run(media.windows_session()))"
        python = self.folder / "local/Owly/venv/Scripts/python.exe"
        asked = [str(python), "-c", ask, str(self.folder / "local/Owly/owly.py")]
        done = subprocess.run(asked, capture_output=True, text=True, timeout=30, check=False)
        self.assertEqual(done.stdout.strip(), "None", done.stderr)
        # Again, as someone does who updates: the new bridge takes the place of the one that runs.
        before = self.bridges()
        self.assertTrue(before, said)
        said = self.install()
        self.assertIn("Done.", said)
        after = self.bridges()
        self.assertTrue(after, said)
        self.assertFalse(before & after, said)

    def test_looking_for_owlys_ends_without_bluetooth(self):
        look = "import faulthandler, sys; faulthandler.dump_traceback_later(50, exit=True); sys.argv[1:] = ['device']; "
        look += "from owly_bridge.cli import main; main()"
        env = {**os.environ, "PYTHONPATH": str(BRIDGE), "PYTHONUNBUFFERED": "1"}
        done = subprocess.run(
            [sys.executable, "-c", look], capture_output=True, text=True, env=env, cwd=self.folder, check=False
        )
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)

    def stop_what_it_started(self):
        # The bridge has a window of its own, and runs as the computer's Python: only its command line has our folder.
        ours = f"$_.CommandLine -like '*{self.folder.name}*' -and $_.ProcessId -ne $PID"
        ours = f"Get-CimInstance Win32_Process | Where-Object {{ {ours} }} | "
        ours += "ForEach-Object { Stop-Process -Force -Id $_.ProcessId }"
        subprocess.run(["powershell", "-NoProfile", "-Command", ours], capture_output=True, check=False)
        time.sleep(2)  # Windows lets go of the files a moment later


class Autostart(FolderCase):
    def test_the_one_that_runs_is_stopped_first(self):
        for system, stop, start in (("mac", "unload", "load"), ("linux", "disable", "enable")):
            asked = []
            with (
                mock.patch.object(autostart, "OS_NAME", system),
                mock.patch.object(autostart.Path, "home", return_value=self.folder),
                mock.patch.multiple(
                    autostart.subprocess,
                    run=lambda command, asked=asked, **_: asked.append(command),
                    call=lambda command, asked=asked: asked.append(command),
                ),
            ):
                autostart.run_autostart(SimpleNamespace(remove=False))
            words = [word for command in asked for word in command if word in (stop, start)]
            self.assertEqual(words, [stop, start])


class Packed(FolderCase):
    def run_it(self, *args):
        file = self.folder / "owly.py"
        file.write_bytes(pack.packed())
        return subprocess.run(
            [sys.executable, str(file), *args], capture_output=True, text=True, cwd=self.folder, check=False
        )

    def test_one_file_runs_by_itself(self):
        self.assertIn("Owly bridge", self.run_it("--version").stdout)
        self.assertNotEqual(self.run_it("nonsense").returncode, 0)

    def test_hooks_run_the_packed_file(self):
        done = self.run_it("install", "claude", "--config-dir", str(self.folder / "config"), "--account", "t")
        self.assertEqual(done.returncode, 0, done.stderr)
        settings = (self.folder / "config" / "settings.json").read_text()
        self.assertIn("owly.py", settings)
        self.assertNotIn("owly_bridge", settings)

    def test_the_same_source_gives_the_same_file(self):
        self.assertEqual(pack.packed(), pack.packed())


if __name__ == "__main__":
    unittest.main()
