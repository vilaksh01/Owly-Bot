# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Reading the end of a Claude Code transcript: the model, what was said last, and a turn that was stopped."""

import unittest

from support import DaemonCase, FolderCase, write_lines
from owly_bridge.agents.transcript import context_of, last_said, model_name, was_interrupted
from owly_bridge.service.watch import notice_interrupts


def said(kind, content, **more):
    return {"type": kind, "message": {"role": kind, "content": content}, **more}


ASK = said("user", "fix it")
WORK = said("assistant", [{"type": "text", "text": "On it"}])
RESULT = said("user", [{"type": "tool_result", "content": "ok"}])
STOPPED = said("user", [{"type": "text", "text": "[Request interrupted by user]"}])
STOPPED_TOOL = said("user", [{"type": "text", "text": "[Request interrupted by user for tool use]"}])


class Transcript(FolderCase):
    def transcript(self, *records):
        return write_lines(self.folder / "t.jsonl", *records)

    def test_model_and_context(self):
        path = self.transcript(
            {
                "message": {
                    "id": "m",
                    "model": "claude-sonnet-5-5-20260101",
                    "usage": {"input_tokens": 100, "output_tokens": 0, "cache_read_input_tokens": 80000},
                }
            },
            '{"half',
        )
        self.assertEqual(context_of(path), {"model": "Sonnet 5.5", "ctxk": 80})
        for nothing in ("/nonexistent", None):
            self.assertEqual(context_of(nothing), {})

    def test_model_names(self):
        for given, shown in (("claude-opus-5-5", "Opus 5.5"), ("claude-fable-5-2", "Fable 5.2"), ("Opus", "Opus")):
            self.assertEqual(model_name(given), shown)

    def test_the_last_words_of_this_turn(self):
        reading = said("assistant", [{"type": "text", "text": "Reading the files first."}])
        tool = said("assistant", [{"type": "tool_use", "name": "Read"}])
        self.assertEqual(
            last_said(self.transcript(ASK, reading, tool, {**RESULT, "toolUseResult": {}}, "junk")),
            "Reading the files first.",
        )
        self.assertEqual(last_said(self.transcript(WORK, said("user", "new question"))), "", "that was an earlier turn")
        for nothing in ("/nonexistent", None):
            self.assertEqual(last_said(nothing), "")

    def test_a_turn_you_stopped(self):
        for records in (
            (ASK, WORK, STOPPED),
            (ASK, WORK, STOPPED_TOOL),
            (ASK, WORK, {"type": "summary"}, STOPPED),
            (STOPPED, {**WORK, "isSidechain": True}),
        ):  # a helper's words are not the turn carrying on
            with self.subTest(records):
                self.assertTrue(was_interrupted(self.transcript(*records)))

    def test_a_turn_that_goes_on(self):
        for records in (
            (ASK, WORK),
            (ASK, WORK, STOPPED, WORK),
            (ASK, WORK, RESULT),
            (ASK, {**STOPPED, "isSidechain": True}),
            (ASK, "{not json"),
        ):
            with self.subTest(records):
                self.assertFalse(was_interrupted(self.transcript(*records)))
        for nothing in ("/nonexistent", None):
            self.assertFalse(was_interrupted(nothing))


class Interrupts(DaemonCase):
    async def test_is_told_once(self):
        path = write_lines(self.folder / "t.jsonl", ASK, WORK)
        await self.daemon.on_agent(
            {"cmd": "agent", "sid": "abc", "agent": "claude", "state": "running", "msg": "core2", "tp": str(path)}, None
        )
        self.wire.clear()
        session = self.daemon.sessions["abc"]
        session.last = (session.last[0] - 10, session.last[1])  # quiet for a while
        await notice_interrupts(self.daemon)
        self.assertEqual(self.wire, [], "nothing said it stopped")
        write_lines(path, ASK, WORK, STOPPED)
        await notice_interrupts(self.daemon)
        await notice_interrupts(self.daemon)
        self.assertEqual([(m["sid"], m["state"], m["msg"]) for m in self.wire], [("abc", "idle", "Interrupted")])


if __name__ == "__main__":
    unittest.main()
