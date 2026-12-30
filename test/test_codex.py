# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What Codex has used, from session files written as Codex writes them (its RolloutLine and TokenCountEvent)."""

import json
import os
import unittest
from datetime import datetime, timezone
from unittest import mock

from support import FolderCase
from owly_bridge.agents.codex import CodexLog, window_message

NOW = 1_800_000_000
HOUR = 3600


def window(used, minutes, reset):
    return {"used_percent": used, "window_minutes": minutes, "resets_at": reset}


def event(at, read=0, cached=0, wrote=0, **limits):
    """One token_count event: the session's totals so far, and the limits if any are given."""
    total = {"input_tokens": read, "cached_input_tokens": cached, "output_tokens": wrote, "total_tokens": read + wrote}
    return {
        "timestamp": datetime.fromtimestamp(at, timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.000Z"),
        "type": "event_msg",
        "payload": {
            "type": "token_count",
            "info": {"total_token_usage": total, "last_token_usage": total, "model_context_window": 272000},
            "rate_limits": {"limit_id": "codex", "primary": None, "secondary": None, **limits} if limits else None,
        },
    }


class Codex(FolderCase):
    def setUp(self):
        super().setUp()
        patch = mock.patch.dict(os.environ, CODEX_HOME=str(self.folder))
        patch.start()
        self.addCleanup(patch.stop)
        self.log = CodexLog()

    def write(self, name, *records, at=NOW, end="\n"):
        path = self.folder / "sessions/2027/01/15" / f"rollout-{name}.jsonl"
        path.parent.mkdir(parents=True, exist_ok=True)
        with open(path, "a", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(r if isinstance(r, str) else json.dumps(r) for r in records) + end)
        os.utime(path, (at, at))

    def test_the_limits_and_when_they_reset(self):
        both = {"primary": window(41.6, 300, NOW + HOUR), "secondary": window(7, 10080, NOW + 50 * HOUR)}
        self.write("a", event(NOW - 60, read=1000, cached=800, wrote=50, **both))
        self.assertEqual(self.log.read(NOW), {"h5": 42, "h5in": HOUR, "d7": 7, "d7in": 50 * HOUR, "tok": 250})
        self.assertEqual(self.log.read(NOW + 2 * HOUR)["h5"], 0, "a window that has ended is an empty one")

    def test_a_plan_with_only_a_week(self):
        said = window_message({"primary": window(130, 10080, None), "secondary": None}, NOW)
        self.assertEqual(said, {"d7": 100})
        self.assertEqual(window_message({"primary": window(5, None, None)}, NOW), {"h5": 5})

    def test_the_newest_report_counts_whatever_file_it_is_in(self):
        self.write("a", event(NOW - 10, primary=window(30, 300, NOW + 9)))
        self.write("b", event(NOW - 90, primary=window(20, 300, NOW + 9)))
        self.assertEqual(self.log.read(NOW)["h5"], 30)

    def test_another_allowance_is_not_the_plan(self):
        self.write("a", event(NOW - 90, primary=window(20, 300, NOW + 9)))
        self.write("b", event(NOW - 10, limit_id="codex_other", primary=window(99, 300, NOW + 9)))
        self.assertEqual(self.log.read(NOW)["h5"], 20)

    def test_tokens_of_the_last_five_hours_each_once(self):
        self.write("a", event(NOW - 6 * HOUR, read=5000), event(NOW - HOUR, read=5600), event(NOW - HOUR, read=5600))
        self.write("b", event(NOW - 60, read=30, wrote=4))
        self.assertEqual(self.log.read(NOW), {"tok": 634})
        self.write("a", event(NOW, read=5601))
        self.assertEqual(self.log.read(NOW), {"tok": 635}, "only what is new is added")

    def test_a_half_written_line_waits(self):
        line = json.dumps(event(NOW, read=9))
        self.write("a", line[:40], end="")
        self.assertIsNone(self.log.read(NOW))
        self.write("a", line[40:])
        self.assertEqual(self.log.read(NOW), {"tok": 9})

    def test_an_old_session_still_tells_the_limits(self):
        old = NOW - 90 * HOUR
        self.write("a", event(old, read=9, secondary=window(55, 10080, NOW + HOUR)), at=old)
        self.assertEqual(self.log.read(NOW), {"d7": 55, "d7in": HOUR, "tok": 0})

    def test_damaged_and_private_lines_are_passed_over(self):
        self.write(
            "a",
            'not json "token_count"',
            {"type": "response_item", "payload": {"type": "message", "content": 'I wrote "token_count"'}},
            {"timestamp": "soon", "payload": {"type": "token_count"}},
            {"payload": ["token_count"]},
            {**event(NOW), "payload": {"type": "token_count", "info": {"total_token_usage": {}}, "rate_limits": 5}},
        )
        self.assertIsNone(self.log.read(NOW))

    def test_without_codex_there_is_nothing(self):
        self.assertIsNone(self.log.read(NOW))


if __name__ == "__main__":
    unittest.main()
