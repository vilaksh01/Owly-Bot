# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What an agent's hooks say, without a bridge running."""

import argparse
import contextlib
import io
import json
import unittest
from unittest import mock

import support  # noqa: F401
from owly_bridge.agents import hooks
from owly_bridge.agents.report import activity, todo_progress


def run_hook(event, **data):
    """(what went to the bridge, what the agent was told) for one event."""
    sent, out = [], io.StringIO()
    said = {"hook_event_name": event, "session_id": "abc", "cwd": "/x/core2", **data}
    with (
        mock.patch.object(hooks, "to_daemon", lambda message, wait=0.0: sent.append(message)),
        mock.patch("sys.stdin", io.StringIO(json.dumps(said))),
        contextlib.redirect_stdout(out),
    ):
        hooks.run_hook(argparse.Namespace(agent="claude", account="work", wait=30))
    return sent[-1], out.getvalue()


class Hooks(unittest.TestCase):
    def test_says_what_the_agent_is_doing(self):
        edit = {"tool_name": "Edit", "tool_input": {"file_path": "/x/core2/ui.cpp"}}
        for event, doing in (
            ("UserPromptSubmit", "Thinking"),
            ("PreToolUse", "Editing ui.cpp"),
            ("PostToolUse", None),
            ("Stop", None),
        ):
            with self.subTest(event):
                message, printed = run_hook(event, **edit)
                self.assertEqual(message.get("doing"), doing)
                self.assertEqual(printed, "", "a hook must print nothing")

    def test_helpers_failures_and_interrupts(self):
        for event, extra, state, words in (
            ("SubagentStart", {"agent_type": "Explore"}, "running", "Helper: Explore"),
            ("SubagentStop", {}, "running", "Helper finished"),
            ("PreCompact", {}, "running", "Making room"),
            ("PostToolUseFailure", {"tool_name": "Bash"}, "running", "Bash failed"),
            ("PostToolUseFailure", {"tool_name": "Bash", "is_interrupt": True}, "idle", "Interrupted"),
            ("Interrupt", {}, "idle", "Interrupted"),
        ):
            with self.subTest(event, **extra):
                message, printed = run_hook(event, transcript_path="/x/t.jsonl", **extra)
                self.assertEqual((message["state"], message.get("doing") or message["msg"]), (state, words))
                self.assertEqual(message["tp"], "/x/t.jsonl")
                self.assertEqual(printed, "")


class Words(unittest.TestCase):
    def test_a_command_is_named_by_its_program(self):
        self.assertEqual(activity("Bash", {"command": "/usr/bin/pio run"}), "Running pio")

    def test_a_to_do_list_becomes_a_count(self):
        todos = [{"status": "completed"}, {"status": "in_progress", "activeForm": "Testing"}]
        self.assertEqual(todo_progress(todos), {"done": 1, "of": 2, "now": "Testing"})
        for damaged in (None, [3]):
            self.assertIsNone(todo_progress(damaged))


if __name__ == "__main__":
    unittest.main()
