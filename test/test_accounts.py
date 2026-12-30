# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Which accounts are signed in here, and what each has used."""

import json
import os
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path
from unittest import mock

from support import FolderCase, write_lines
from owly_bridge.agents.accounts import account_label, claude_accounts
from owly_bridge.agents.limits import codexbar_message, codexbar_read
from owly_bridge.agents.transcript import TokenMeter

MAC = (
    '[{"provider":"claude","usage":{"primary":{"usedPercent":41.6,"resetsAt":"2099-01-01T00:00:00Z"},'
    '"secondary":{"usedPercent":130}}}]'
)
WINDOWS = (
    '{"provider":"codex","usage":{"primary":{"used_percent":5,"resets_at":"2000-01-01T00:00:00+00:00"},'
    '"secondary":{"used_percent":7,"isSyntheticPlaceholder":true}}}'
)


class Accounts(FolderCase):
    def setUp(self):
        super().setUp()
        for folder, file, email in (
            (".claude", ".claude.json", "sam@work.com"),
            (".claude-home", ".claude-home/.claude.json", "sam@home.net"),
            (".claude-side", ".claude-side/.claude.json", "pat@work.com"),
        ):
            (self.folder / folder).mkdir()
            (self.folder / file).write_text(json.dumps({"oauthAccount": {"emailAddress": email}}))
        (self.folder / ".claude-empty").mkdir()
        env = {name: value for name, value in os.environ.items() if name != "CLAUDE_CONFIG_DIR"}
        for patch in (
            mock.patch.object(Path, "home", lambda: self.folder),
            mock.patch.dict(os.environ, env, clear=True),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def test_finds_every_signed_in_folder(self):
        self.assertEqual([email for _, email in claude_accounts()], ["sam@work.com", "sam@home.net", "pat@work.com"])

    def test_names_are_only_as_long_as_they_need_to_be(self):
        self.assertEqual(account_label("claude", None), "sam@work")
        with mock.patch.dict(os.environ, CLAUDE_CONFIG_DIR=str(self.folder / ".claude-side")):
            self.assertEqual(account_label("claude", None), "pat")


class CodexBar(FolderCase):
    def test_reads_both_shapes(self):
        mac, windows = codexbar_message(MAC, "claude", "me"), codexbar_message(WINDOWS, "codex", "default")
        self.assertEqual((mac["h5"], mac["d7"]), (42, 100))
        self.assertGreater(mac["h5in"], 0)
        self.assertNotIn("d7in", mac)
        self.assertEqual(windows, {"cmd": "usage", "agent": "codex", "acct": "default", "h5": 5, "h5in": 0})

    def test_damaged_answers_are_no_answer(self):
        for text in ("", "nope", "[]", '{"error":"x"}', "[1,2]", '{"usage":null}', '{"usage":{"primary":3}}'):
            with self.subTest(text):
                self.assertIsNone(codexbar_message(text, "claude", "me"))

    @unittest.skipIf(os.name == "nt", "the stand-in program is a shell script")
    def test_reads_the_answer_of_a_program_that_also_failed(self):
        program = self.folder / "codexbar"
        program.write_text(f"#!/bin/sh\ncat <<'X'\n{MAC}\nX\nexit 1\n")
        program.chmod(0o755)
        self.assertEqual(codexbar_read(str(program), "claude")["h5"], 42)


class Tokens(FolderCase):
    def test_counts_each_answer_of_the_last_hours_once(self):
        now = datetime.now(timezone.utc)

        def answer(name, at, tokens_in, tokens_out):
            return {
                "timestamp": at.isoformat().replace("+00:00", "Z"),
                "message": {"id": name, "usage": {"input_tokens": tokens_in, "output_tokens": tokens_out}},
            }

        (self.folder / "projects/p").mkdir(parents=True)
        log = write_lines(
            self.folder / "projects/p/a.jsonl",
            answer("old", now - timedelta(hours=9), 999, 999),
            answer("one", now, 1000, 500),
            answer("one", now, 1000, 500),
            "junk",
            answer("two", now, 2000, 0),
        )
        meter = TokenMeter()
        self.assertEqual(meter.total(self.folder), 3500)
        with log.open("a") as file:
            file.write(json.dumps(answer("three", now, 100, 0)) + '\n{"half')
        self.assertEqual(meter.total(self.folder), 3600)
        self.assertEqual(meter.total(self.folder), 3600, "counted again")


if __name__ == "__main__":
    unittest.main()
