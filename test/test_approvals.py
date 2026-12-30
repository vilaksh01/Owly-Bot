# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Saying yes from Owly: only to a request that can be read there in full, and only what was asked."""

import contextlib
import io
import json
import unittest
from argparse import Namespace
from unittest import mock

import support  # noqa: F401
from owly_bridge.agents import hooks
from owly_bridge.agents.questions import MAX_HINT, hook_output, readable_hint, request_key


class Readable(unittest.TestCase):
    def test_a_request_is_shown_whole(self):
        for tool, asked, shown in (
            ("Bash", {"command": "make test", "description": "Harmless"}, "make test"),
            ("Read", {"file_path": "/x/a.py"}, "/x/a.py"),
            ("WebFetch", {"url": "https://example.org", "prompt": "p"}, "https://example.org"),
            ("Grep", {"pattern": "key", "path": "/x"}, "key in /x"),
            ("Bash", {"command": "x" * MAX_HINT}, "x" * MAX_HINT),
        ):
            with self.subTest(tool, **asked):
                self.assertEqual(readable_hint(tool, asked), shown)

    def test_what_cannot_be_read_in_full_is_for_the_computer(self):
        for tool, asked in (
            ("Bash", {"command": "x" * (MAX_HINT + 1)}),
            ("Bash", {"command": "ls\nrm -rf /"}),
            ("Bash", {"command": "ls\t\x1b[2K"}),
            ("Bash", {"command": "rm \u202egnp.exe"}),  # letters that change the order of the others
            ("Bash", {"command": "l\u0455"}),  # a letter that only looks like an s
            ("Bash", {}),
            ("Edit", {"file_path": "/x/a.py"}),  # the change itself would not be seen
            ("mcp__shop__buy", {"query": "x"}),
        ):
            with self.subTest(tool, **asked):
                self.assertIsNone(readable_hint(tool, asked))

    def test_a_different_request_has_a_different_key(self):
        asked = {"tool_name": "Bash", "tool_input": {"command": "ls", "timeout": 5}}
        same = {"tool_input": {"timeout": 5, "command": "ls"}, "tool_name": "Bash"}
        self.assertEqual(request_key(asked), request_key(same))
        self.assertNotEqual(request_key(asked), request_key({**asked, "tool_input": {"command": "ls ", "timeout": 5}}))


class Permission(unittest.TestCase):
    def decide(self, answer, agent="claude", wait=30, command="make"):
        """(what the device was asked, what Claude Code was told)"""
        sent, out = [], io.StringIO()

        def to_daemon(message, wait=0.0):
            sent.append(message)
            return answer if message["cmd"] == "ask" else None

        said = {
            "hook_event_name": "PermissionRequest",
            "session_id": "abc",
            "cwd": "/x/p",
            "tool_name": "Bash",
            "tool_input": {"command": command},
        }
        with (
            mock.patch.object(hooks, "to_daemon", to_daemon),
            mock.patch("sys.stdin", io.StringIO(json.dumps(said))),
            contextlib.redirect_stdout(out),
        ):
            hooks.run_hook(Namespace(agent=agent, account="work", wait=wait))
        told = json.loads(out.getvalue())["hookSpecificOutput"]["decision"] if out.getvalue() else None
        return [m for m in sent if m["cmd"] == "ask"], told

    def test_yes_and_no(self):
        asked, told = self.decide({"decision": "once"})
        self.assertEqual((asked[0]["tool"], asked[0]["hint"], told), ("Bash", "make", {"behavior": "allow"}))
        self.assertEqual(self.decide({"decision": "deny"})[1]["behavior"], "deny")

    def test_anything_else_decides_nothing(self):
        for answer in (None, {}, {"decision": None}, {"decision": "later"}, {"decision": "always"}, {"decision": True}):
            with self.subTest(answer=answer):
                self.assertIsNone(self.decide(answer)[1])

    def test_not_asked_when_owly_may_not_answer(self):
        for how in ({"agent": "codex"}, {"wait": 0}, {"command": "a\nb"}):
            with self.subTest(**how):
                self.assertEqual(self.decide({"decision": "once"}, **how), ([], None))


class Orders(unittest.TestCase):
    def test_stop_ends_the_turn_and_refuses_the_call(self):
        before = hook_output("PreToolUse", {"halt": True, "say": "and a message"})
        self.assertFalse(before["continue"])
        self.assertEqual(before["hookSpecificOutput"]["permissionDecision"], "deny")
        self.assertNotIn("hookSpecificOutput", hook_output("PostToolUse", {"halt": True}))
        self.assertIsNone(hook_output("Stop", {"halt": True}), "it has already stopped")

    def test_a_message_is_handed_over_where_it_can_be(self):
        self.assertIn("Hi", hook_output("PostToolUse", {"say": "Hi"})["hookSpecificOutput"]["additionalContext"])
        self.assertEqual(hook_output("Stop", {"say": "Hi"})["decision"], "block")
        self.assertIsNone(hook_output("PreToolUse", {"say": "Hi"}))
        self.assertIsNone(hook_output("Stop", {}))


if __name__ == "__main__":
    unittest.main()
