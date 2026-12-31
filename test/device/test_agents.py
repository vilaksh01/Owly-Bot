# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Every agent screen and button, from end to end: Claude Code's hooks, the bridge, Bluetooth and the device.

    python3 -m unittest discover -s test/device -p test_agents.py

A made-up Claude session works in a throwaway git project. This presses the device's screen over USB and reads back what
it shows. The bridge is started here, with stand-ins for the clipboard and `code`, so your clipboard and editor are left
alone. Needs an Owly on USB that is paired with this Mac, no other bridge running, and pyserial.
"""

import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.device import Device

AGENTS = 3  # the page
PORT = 47801  # not the usual one: an agent you are using meanwhile would talk to this bridge, and ask in its turn
PROGRAM = ROOT / "bridge/owly.py"
PYTHON = next((str(path) for path in [ROOT / "bridge/.venv/bin/python"] if path.exists()), sys.executable)
PROMPT = "Add a dark mode toggle to the settings screen and remember the choice after a restart"
REPLY = "I added the toggle and saved the choice. Run the app to check it looks right."
KEY_H, KEY_I, KEY_OK = (195, 118), (240, 70), (295, 214)  # keys of the on-screen keyboard


class Project:
    """A folder with a git project to work in, and what the stand-ins were given."""

    def __init__(self, folder):
        self.folder = Path(folder)
        self.path = self.folder / "demo-app"
        self.clipboard, self.opened = self.folder / "clipboard.txt", self.folder / "opened.txt"
        self.programs = self.folder / "bin"
        for made in (self.path, self.programs):
            made.mkdir()
        self.stand_in("pbcopy", f'cat > "{self.clipboard}"')
        self.stand_in("code", f'echo "$@" > "{self.opened}"')
        self.git("init", "-q", "-b", "main")
        (self.path / "settings.py").write_text('THEME = "dark"\n')
        (self.path / "README.md").write_text("hello\n")
        self.git("add", "-A")
        self.git("commit", "-qm", "Create the settings screen with its first options")
        (self.path / "settings.py").write_text('THEME = "light"\nTOGGLE = True\n')
        (self.path / "toggle_widget.py").write_text("notes\n")

    def stand_in(self, name, script):
        (self.programs / name).write_text(f"#!/bin/sh\n{script}\n")
        (self.programs / name).chmod(0o755)

    def git(self, *args):
        subprocess.run(
            ["git", "-C", self.path, "-c", "user.name=Test", "-c", "user.email=test@example.invalid", *args], check=True
        )

    def edit(self):
        return {
            "tool_name": "Edit",
            "tool_input": {
                "file_path": str(self.path / "settings.py"),
                "old_string": "dark",
                "new_string": "light\nTOGGLE = True",
            },
        }


def bash(command):
    return {"tool_name": "Bash", "tool_input": {"command": command}}


class Hook:
    """One run of the hook command, as Claude Code runs it."""

    def __init__(self, project, event, wait=None, **data):
        said = {
            "session_id": "e2e-owly",
            "cwd": str(project.path),
            "hook_event_name": event,
            "transcript_path": str(project.folder / "transcript.jsonl"),
            **data,
        }
        env = {**os.environ, "CLAUDE_PROJECT_DIR": str(project.path), "OWLY_PORT": str(PORT)}
        env.pop("CLAUDE_CONFIG_DIR", None)
        command = [PYTHON, str(PROGRAM), "hook", "claude", "--account", "e2e"] + (["--wait", str(wait)] if wait else [])
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env=env)
        self.process.stdin.write(json.dumps(said))
        self.process.stdin.close()
        self.process.stdin = None

    def waiting(self):
        return self.process.poll() is None

    def answer(self, limit=40):
        """What it told Claude Code, or None."""
        try:
            out, _ = self.process.communicate(timeout=limit)
        except subprocess.TimeoutExpired:
            self.process.kill()
            raise
        return json.loads(out) if out.strip() else None


class AgentCase(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with socket.socket() as knock:  # it would hold the link to the device
            if knock.connect_ex(("127.0.0.1", 47800)) == 0:
                raise RuntimeError("Another bridge is running. Stop it first.")
        folder = tempfile.TemporaryDirectory(prefix="owly-e2e-")
        cls.addClassCleanup(folder.cleanup)
        cls.project = Project(folder.name)
        words = "The setting is stored in settings.py, so I will add the toggle there first and then the control."
        (cls.project.folder / "transcript.jsonl").write_text(
            json.dumps({"type": "assistant", "message": {"content": [{"type": "text", "text": words}]}}) + "\n"
        )
        path = os.pathsep.join([str(cls.project.programs), os.environ["PATH"]])
        log = (cls.project.folder / "bridge.log").open("w")
        cls.addClassCleanup(log.close)
        bridge = subprocess.Popen(
            [PYTHON, "-u", str(PROGRAM), "run"],
            stdout=log,
            stderr=log,
            env={**os.environ, "PATH": path, "OWLY_PORT": str(PORT)},
        )
        cls.addClassCleanup(bridge.wait)
        cls.addClassCleanup(bridge.terminate)
        cls.owly = Device()
        cls.addClassCleanup(cls.owly.close)
        cls.owly.start()
        if not cls.owly.linked(90):
            raise RuntimeError(
                "Owly did not connect to the bridge. Is another bridge running?\n"
                + (cls.project.folder / "bridge.log").read_text()
            )

    def setUp(self):
        """A session at work, open on the device."""
        self.hook("SessionStart", model="claude-sonnet-5-5")
        self.hook("UserPromptSubmit", prompt=PROMPT)
        self.hook("PreToolUse", tool_name="Read", tool_input={"file_path": str(self.project.path / "settings.py")})
        self.hook("PreToolUse", **self.project.edit())
        self.hook("PostToolUse", **self.project.edit())
        self.addCleanup(self.owly.page, 0)
        self.addCleanup(self.hook, "SessionEnd")
        self.open_session()

    def tearDown(self):
        self.assertEqual(self.owly.faults, [])

    def hook(self, event, **data):
        return Hook(self.project, event, **data).answer()

    def next_step(self):
        """What Claude is told after its next step."""
        return self.hook("PostToolUse", **self.project.edit())

    def open_session(self):
        self.owly.page(0, 0.8)
        self.owly.page(AGENTS)
        if not self.owly.wait_for("demo-app"):
            said = (self.project.folder / "bridge.log").read_text()[-600:]
            self.fail(f"no session on {self.owly.words()}\nlinks: {self.owly.say('who', 1)}\nthe bridge: {said}")
        self.owly.tap("demo-app", exact=False, wait=3)

    def act(self, key):
        """Press one of the keys under Actions."""
        if not self.owly.find("Actions"):
            self.open_session()
        self.owly.tap("Actions")
        self.owly.tap(key)

    def check_layout(self, cut_rows=False):
        """cut_rows: rows that open in full on a tap may end in "..."."""
        found = self.owly.audit()
        self.assertEqual([line for line in found if not (cut_rows and line.startswith("audit short"))], [])


class Screens(AgentCase):
    def test_list(self):
        self.owly.page(AGENTS)
        self.check_layout()

    def test_live(self):
        for tab in ("Live", "Files", "Commits", "Actions"):
            self.assertTrue(self.owly.find(tab), tab)
        self.assertTrue(self.owly.shows("Prompt", "Edited settings.py", "Reply"), self.owly.words())
        self.check_layout(cut_rows=True)
        self.owly.tap("Prompt")
        self.assertTrue(self.owly.shows(PROMPT[:100], "Close"), "a step opens in full")
        self.check_layout()

    def test_files(self):
        self.owly.tap("Files", wait=3)
        self.assertTrue(self.owly.shows("files changed", "settings.py", "toggle_widget.py"), self.owly.words())
        self.check_layout()

    def test_commits(self):
        self.owly.tap("Commits", wait=2)
        self.assertTrue(self.owly.shows("not committed", "Create the settings"), self.owly.words())
        self.check_layout(cut_rows=True)
        self.owly.tap("Create the settings", exact=False)
        self.assertTrue(self.owly.shows("first options"), "a commit opens in full")
        self.check_layout()

    def test_actions(self):
        self.owly.tap("Actions")
        for key in ("Stop", "Steer", "Recap", "Copy reply", "Open project", "Notify me"):
            self.assertTrue(self.owly.find(key), key)
        self.check_layout()

    def clock(self):
        """Seconds on the session's clock, at the top."""
        times = [re.fullmatch(r"(\d+):(\d\d)", words) for _, y, words in self.owly.texts() if 25 < y < 60]
        return next(int(time[1]) * 60 + int(time[2]) for time in times if time)

    def test_the_link_drops_and_comes_back(self):
        before = self.clock()
        self.owly.frame()  # Bluetooth makes way for a screenshot
        self.assertTrue(self.owly.linked())
        # Usually at once. When the first try to connect fails, the bridge waits 5 seconds before the next.
        self.assertTrue(self.owly.wait_for("Actions", 15), f"no longer in the session: {self.owly.words()}")
        self.assertGreater(self.clock(), before)


class Steering(AgentCase):
    def test_a_ready_message(self):
        self.act("Steer")
        self.assertTrue(self.owly.find("Run the tests") and self.owly.find("Type your own..."))
        self.check_layout()
        self.owly.tap("Run the tests", wait=1.5)
        self.assertTrue(self.owly.shows("Sent, waiting"))
        self.assertIn("Run the tests", json.dumps(self.next_step()))
        self.assertIsNone(self.next_step(), "it is delivered only once")
        time.sleep(1)
        self.assertFalse(self.owly.shows("Sent, waiting"))

    def test_recap(self):
        self.act("Recap")
        self.assertIn("what have you done", json.dumps(self.next_step()))

    def test_your_own_words(self):
        self.act("Steer")
        self.owly.tap("Type your own...", wait=1.7)
        for key in (KEY_H, KEY_I, KEY_OK):
            self.owly.touch(*key)
        self.assertIn("from their Owly device: hi", json.dumps(self.next_step()))

    def test_a_message_as_it_finishes_keeps_it_going(self):
        self.act("Steer")
        self.owly.tap("Keep it simple")
        out = self.hook("Stop", last_assistant_message=REPLY)
        self.assertEqual(out["decision"], "block")
        self.assertIn("Keep it simple", out["reason"])

    def test_stop_asks_twice(self):
        self.act("Stop")
        self.assertTrue(self.owly.find("Tap again"))
        time.sleep(4)
        self.assertIsNone(self.hook("PreToolUse", **bash("make test")), "one tap alone stopped it")
        self.act("Stop")
        self.owly.tap("Tap again", wait=1)
        out = self.hook("PreToolUse", **bash("make deploy"))
        self.assertIs(out["continue"], False)
        self.assertEqual(out["hookSpecificOutput"]["permissionDecision"], "deny")


class Finished(AgentCase):
    def setUp(self):
        super().setUp()
        self.act("Notify me")
        self.assertTrue(self.owly.find("Notifying"))
        self.hook("Stop", last_assistant_message=REPLY)
        time.sleep(6)
        self.open_session()

    def test_the_reply(self):
        self.owly.tap("Live", wait=2)
        self.assertTrue(self.owly.shows("Reply", "I added the toggle"), self.owly.words())
        self.check_layout(cut_rows=True)

    def test_copy_reply(self):
        self.act("Copy reply")
        time.sleep(2)
        self.assertEqual(self.project.clipboard.read_text(), REPLY)
        self.check_layout()

    def test_open_project(self):
        self.act("Open project")
        time.sleep(2)
        self.assertEqual(self.project.opened.read_text().strip(), str(self.project.path))

    def test_dismiss(self):
        self.act("Dismiss")
        self.owly.page(AGENTS)
        self.assertFalse(self.owly.shows("demo-app"))


class Approvals(AgentCase):
    def ask(self, command):
        """Claude Code asks whether it may, and waits."""
        self.hook("PreToolUse", **bash(command))
        hook = Hook(self.project, "PermissionRequest", wait=30, **bash(command))
        self.assertTrue(self.owly.wait_for("Allow Bash?"))
        return hook

    def test_approve_has_to_be_held(self):
        hook = self.ask("rm -rf build && make all")
        self.assertTrue(self.owly.shows("rm -rf build"))
        self.check_layout()
        at = self.owly.find("Approve")
        self.owly.touch(*at, 1.5)
        self.assertTrue(hook.waiting(), "a brush of Approve must do nothing")
        self.owly.hold(*at, 1800)
        self.assertIn("allow", json.dumps(hook.answer(10)))

    def test_deny(self):
        hook = self.ask("git push --force")
        self.owly.tap("Deny")
        self.assertIn("deny", json.dumps(hook.answer(10)))

    def test_later_leaves_it_for_the_computer(self):
        hook = self.ask("echo later")
        self.assertTrue(hook.waiting())
        self.owly.tap("Later")
        self.assertIsNone(hook.answer(10))

    def test_a_question(self):
        question = {
            "question": "Which control should the dark mode setting use?",
            "header": "Control",
            "multiSelect": False,
            "options": [{"label": "A switch", "description": "x"}, {"label": "A list", "description": "y"}],
        }
        hook = Hook(
            self.project, "PreToolUse", wait=30, tool_name="AskUserQuestion", tool_input={"questions": [question]}
        )
        self.assertTrue(self.owly.wait_for("Which control"))
        self.assertTrue(self.owly.find("A switch"))
        self.check_layout()
        self.owly.tap("A list")
        answers = hook.answer(10)["hookSpecificOutput"]["updatedInput"]["answers"]
        self.assertEqual(list(answers.values()), ["A list"])


if __name__ == "__main__":
    unittest.main()
