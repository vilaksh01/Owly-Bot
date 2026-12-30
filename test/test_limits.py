# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""How much of your plan is used: read from Claude Code's own words, and from its status line."""

import argparse
import contextlib
import io
import json
import subprocess
import unittest
from datetime import datetime
from pathlib import Path
from unittest import mock

from support import FolderCase
from owly_bridge.agents import limits, statusline

NOW = datetime(2026, 12, 20, 14, 0)
HOUR, DAY = 3600, 86400


class Reset(unittest.TestCase):
    def test_a_time_becomes_seconds(self):
        for words, seconds in (
            ("resets 3pm", HOUR),
            ("resets 3:10pm (Europe/Paris)", HOUR + 600),
            ("resets 2pm", DAY),  # now: the next one is tomorrow
            ("resets 12am", 10 * HOUR),
            ("resets 12pm", 22 * HOUR),
            ("resets Dec 23 at 3pm", 3 * DAY + HOUR),
            ("resets Dec 23, 3pm", 3 * DAY + HOUR),
            ("resets Jan 2 at 2pm", 13 * DAY),  # next year
            ("resets Dec 20 at 1pm", 0),  # just gone
        ):
            with self.subTest(words):
                self.assertEqual(limits.seconds_until(words, NOW), seconds)

    def test_what_is_not_a_time_is_none(self):
        for words in (
            "",
            "resets soon",
            "resets 15:00",
            "resets Feb 30 at 3pm",
            "resets Xyz 3 at 3pm",
            "resets 3:75pm",
        ):
            with self.subTest(words):
                self.assertIsNone(limits.seconds_until(words, NOW))


class Usage(unittest.TestCase):
    def test_reads_both_windows(self):
        said = (
            "Current session: 41.6% used \u00b7 resets 3pm\n"
            "Current week (all models): 7% used \u00b7 resets Dec 23 at 3pm\n"
            "Current week (Opus): 90% used"
        )
        self.assertEqual(limits.parse_usage(said, NOW), {"h5": 42, "h5in": HOUR, "d7": 7, "d7in": 3 * DAY + HOUR})

    def test_a_figure_without_a_reset_still_counts(self):
        self.assertEqual(limits.parse_usage("Current session: 130% used"), {"h5": 100})
        self.assertEqual(limits.parse_usage("Not signed in"), {})


class AskingClaude(FolderCase):
    def ask(self, folder=None, **answer):
        """What claude_usage makes of an answer, and how it asked."""
        run = mock.Mock(**answer)
        with (
            mock.patch.object(Path, "home", lambda: self.folder),
            mock.patch.object(limits.subprocess, "run", run),
            mock.patch.dict(limits.os.environ, CLAUDECODE="1", CLAUDE_CONFIG_DIR="/elsewhere"),
        ):
            return limits.claude_usage("claude", folder or self.folder / ".claude"), run.call_args[1]

    def said(self, **answer):
        return mock.Mock(stdout=json.dumps(answer))

    def test_an_answer_without_a_model_is_read(self):
        used, how = self.ask(return_value=self.said(num_turns=0, result="Current session: 5% used"))
        self.assertEqual(used, {"h5": 5})
        self.assertNotIn("CLAUDECODE", how["env"])
        self.assertNotIn("CLAUDE_CONFIG_DIR", how["env"], "the usual account is asked for by saying nothing")
        self.assertEqual(json.loads((self.folder / ".owly/usage-settings.json").read_text()), {"disableAllHooks": True})

    def test_another_account_is_asked_in_its_own_folder(self):
        other = self.folder / ".claude-work"
        _, how = self.ask(other, return_value=self.said(num_turns=0, result=""))
        self.assertEqual(how["env"]["CLAUDE_CONFIG_DIR"], str(other))

    def test_a_question_that_reached_a_model_is_never_asked_again(self):
        self.assertIsNone(self.ask(return_value=self.said(num_turns=1, result="Hello"))[0])

    def test_no_answer_is_no_figures(self):
        for answer in (
            {"return_value": mock.Mock(stdout="not json")},
            {"return_value": mock.Mock(stdout="[]")},
            {"side_effect": FileNotFoundError()},
            {"side_effect": subprocess.TimeoutExpired("claude", 60)},
        ):
            with self.subTest(**answer):
                self.assertEqual(self.ask(**answer)[0], {})


class Program(FolderCase):
    def test_the_newest_one_is_asked(self):
        name = "claude.exe" if limits.OS_NAME == "windows" else "claude"
        old, new = self.folder / ".claude/local" / name, self.folder / ".local/bin" / name
        broken = self.folder / ".vscode/extensions/anthropic.claude-code-9/resources/native-binary" / name
        for program in (old, new, broken):
            program.parent.mkdir(parents=True)
            program.write_text("")
        versions = {str(old): "1.9.12 (Claude Code)", str(new): "1.10.0 (Claude Code)", str(broken): ""}
        with (
            mock.patch.object(Path, "home", lambda: self.folder),
            mock.patch.object(limits.shutil, "which", lambda name: None),
            mock.patch.object(limits, "output", lambda command, timeout: versions[command[0]]),
            mock.patch.dict(limits.os.environ, OWLY_CLAUDE=""),
        ):
            self.assertEqual(limits.claude_program(), str(new))
            for program in (old, new):
                program.unlink()
            self.assertIsNone(limits.claude_program(), "one that cannot say its version is not used")


class StatusLine(unittest.TestCase):
    FULL = {
        "session_id": "0123456789abcdef",
        "cwd": "/x/core2/",
        "model": {"display_name": "Opus"},
        "context_window": {"used_percentage": 41.5},
        "rate_limits": {
            "five_hour": {"used_percentage": 23.4, "resets_at": 1000 + HOUR},
            "seven_day": {"used_percentage": 0, "resets_at": 10},
        },
    }

    def run_line(self, raw, up=True, wrap=None):
        sent, out = [], io.StringIO()
        with (
            mock.patch.object(statusline, "to_daemon", sent.append),
            mock.patch.object(statusline, "daemon_up", lambda: up),
            mock.patch.object(statusline.time, "time", lambda: 1000),
            mock.patch("sys.stdin", io.StringIO(raw)),
            contextlib.redirect_stdout(out),
        ):
            statusline.run_statusline(argparse.Namespace(account="work", wrap=wrap))
        return sent, out.getvalue().strip()

    def test_the_figures_go_to_owly_and_onto_the_line(self):
        sent, line = self.run_line(json.dumps(self.FULL))
        self.assertEqual(
            sent,
            [
                {"cmd": "usage", "agent": "claude", "acct": "work", "h5": 23, "h5in": HOUR, "d7": 0, "d7in": 0},
                {"cmd": "meta", "sid": "0123456789ab", "model": "Opus", "ctx": 42},
            ],
        )
        self.assertEqual(line, "Opus | core2 | 5h 23% | 7d 0%")

    def test_what_is_missing_is_left_out(self):
        self.assertEqual(self.run_line("{}"), ([], ""))
        self.assertEqual(
            self.run_line('{"rate_limits": null, "model": null, "cwd": "/a/b"}', up=False)[1], "b | Owly off"
        )
        self.assertEqual(self.run_line("not json"), ([], ""))

    def test_a_line_you_already_had_is_kept(self):
        with mock.patch.object(statusline.subprocess, "run") as run:
            sent, line = self.run_line(json.dumps(self.FULL), wrap="my-line --short")
        self.assertEqual((len(sent), line), (2, ""))
        self.assertEqual(run.call_args[0], ("my-line --short",))
        self.assertEqual(json.loads(run.call_args[1]["input"]), self.FULL, "it is given what Claude Code said")


if __name__ == "__main__":
    unittest.main()
