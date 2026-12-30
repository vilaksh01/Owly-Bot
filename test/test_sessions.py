# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Sessions through the bridge: the real hook command, a real local port, and a list in place of the device."""

import asyncio
import json
import unittest
from unittest import mock

from support import DaemonCase
from owly_bridge.service import watch
from owly_bridge.system import HOST

QUESTION = {
    "questions": [{"question": "Which colour?", "header": "C", "options": [{"label": "Red"}, {"label": "Blue"}]}]
}
READ = {"tool_name": "Read", "tool_input": {"file_path": "a"}}


class Control(DaemonCase):
    """Stop and Steer on the device."""

    async def asyncSetUp(self):
        await self.listen()
        self.assertIsNone(await self.hook("UserPromptSubmit", prompt="fix the bug"))
        self.assertEqual(self.wire[-1]["task"], "fix the bug")

    async def test_a_message_is_handed_over_once_after_a_step(self):
        self.hear(cmd="steer", sid="s1", text="Run the tests")
        self.assertIsNone(await self.hook("PreToolUse", **READ), "it waits for a result")
        out = await self.hook("PostToolUse", **READ)
        self.assertIn("Run the tests", out["hookSpecificOutput"]["additionalContext"])
        self.assertTrue(self.wire[-1]["heard"])
        self.assertIsNone(await self.hook("PostToolUse", **READ), "handed over twice")

    async def test_stop_refuses_the_next_step(self):
        self.hear(cmd="halt", sid="s1")
        out = await self.hook("PreToolUse", **READ)
        self.assertIs(out["continue"], False)
        self.assertEqual(out["hookSpecificOutput"]["permissionDecision"], "deny")
        self.assertIsNone(await self.hook("PreToolUse", **READ))

    async def test_a_message_keeps_a_finishing_turn_going(self):
        self.hear(cmd="steer", sid="s1", text="Commit")
        out = await self.hook("Stop", last_assistant_message="**All** good")
        self.assertEqual(out["decision"], "block")
        self.assertEqual((self.wire[-1]["state"], self.wire[-1]["reply"]), ("running", "All good"))
        self.assertIsNone(await self.hook("Stop"))
        self.assertEqual(self.wire[-1]["state"], "done")

    async def test_an_old_stop_does_not_hit_the_next_task(self):
        self.hear(cmd="halt", sid="s1")
        await self.hook("UserPromptSubmit", prompt="next job")
        self.assertIsNone(await self.hook("PreToolUse", **READ))

    async def test_what_is_private_stays_here(self):
        await self.hook("PostToolUse", transcript_path="/x/t.jsonl", **READ)
        for name in ("want", "folder", "cwd", "tp", "event"):
            self.assertNotIn(f'"{name}"', json.dumps(self.wire))


class Questions(DaemonCase):
    def on_sent(self, message):
        if message.get("cmd") == "ask":
            self.assertEqual(message["options"], ["Red", "Blue"])
            self.hear(cmd="permission", id=message["id"], decision="option", choice=1)

    async def test_a_question_is_answered_on_the_device(self):
        await self.listen()
        with mock.patch.object(self.daemon.link, "feed", self.later(self.daemon.link.feed)):
            out = await self.hook("PreToolUse", tool_name="AskUserQuestion", tool_input=QUESTION, wait=5)
        answer = out["hookSpecificOutput"]
        self.assertEqual(answer["permissionDecision"], "allow")
        self.assertEqual(answer["updatedInput"]["answers"], {"Which colour?": "Blue"})

    @staticmethod
    def later(feed):
        """The device's answer comes a moment after the question."""
        return lambda data: asyncio.get_running_loop().call_later(0.05, feed, data)

    async def test_any_script_gets_through(self):
        await self.listen()
        await self.hook("UserPromptSubmit", prompt="fix — ā ž 漢")
        self.assertEqual(self.wire[-1]["task"], "fix — ā ž 漢")


class Sessions(DaemonCase):
    async def news(self, **message):
        await self.daemon.on_agent({"cmd": "agent", "sid": "s", **message}, None)

    async def test_model_and_context_join_the_session(self):
        await self.daemon.on_meta({"cmd": "meta", "sid": "s", "model": "Opus", "ctx": 10})
        self.assertEqual(self.wire, [], "there is no session yet")
        await self.news(state="running", task="fix")
        self.assertEqual((self.wire[-1]["model"], self.wire[-1]["ctx"]), ("Opus", 10))
        self.wire.clear()
        await self.daemon.on_meta({"cmd": "meta", "sid": "s", "model": "Opus", "ctx": 10})
        self.assertEqual(self.wire, [], "nothing changed")
        await self.daemon.on_meta({"cmd": "meta", "sid": "s", "model": "Opus", "ctx": 11})
        self.assertEqual(self.wire, [{"cmd": "agent", "sid": "s", "state": "running", "model": "Opus", "ctx": 11}])

    async def test_tasks_become_a_count(self):
        step = {"id": "1", "name": "Build"}
        await self.news(state="running", event="TaskCreated", step=step)
        self.assertEqual(self.wire[-1]["todo"], {"done": 0, "of": 1, "now": "Build"})
        await self.news(state="running", event="TaskCompleted", step=step)
        self.assertEqual(self.wire[-1]["todo"], {"done": 1, "of": 1, "now": ""})

    async def test_an_ended_session_leaves_nothing_behind(self):
        await self.news(state="running", cwd="/p", event="TaskCreated", step={"id": "1", "name": "Build"})
        await self.news(state="gone")
        self.assertEqual(self.daemon.sessions, {})

    async def test_a_new_connection_is_told_how_things_are(self):
        await self.news(state="running", task="fix")
        self.wire.clear()
        with mock.patch("owly_bridge.service.daemon.load_actions", list):
            await self.daemon.on_connected(testing=True)
        self.daemon.on_disconnected()
        self.assertEqual([m.get("cmd") for m in self.wire], [None, "hello", "actions", "agent"])
        self.assertEqual((self.wire[-1]["state"], self.wire[-1]["ran"], self.wire[-1]["heard"]), ("running", 0, True))

    async def test_each_account_is_announced_with_what_it_used(self):
        with mock.patch.object(watch, "claude_accounts", lambda folders: [(self.folder, "pat@work.com")]):
            await watch.announce_accounts(self.daemon)
        self.assertEqual(self.wire, [{"cmd": "usage", "agent": "claude", "acct": "pat", "host": HOST, "tok": 0}])
        self.wire.clear()
        with mock.patch.object(watch, "claude_accounts", lambda folders: []):
            await watch.announce_accounts(self.daemon)
        self.assertEqual(self.wire, [{"cmd": "usage", "agent": "claude", "acct": "pat", "host": ""}], "signed out")

    async def test_damaged_lines_are_ignored(self):
        self.daemon.link.feed(b'5\n[1\n{"cmd":"unknown"}\n')
        await self.listen()
        for line in (b"[1\n", b"5\n", b'{"cmd":"ask"}\n'):
            reader, writer = await asyncio.open_connection("127.0.0.1", self.port)
            writer.write(line)
            self.assertEqual(await reader.read(), b"")
            writer.close()
        self.assertEqual(self.wire, [])


if __name__ == "__main__":
    unittest.main()
