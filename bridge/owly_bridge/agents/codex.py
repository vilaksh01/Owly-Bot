# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What Codex has used, from the session files it keeps on this computer. The same on a Mac, Windows and Linux.

Codex writes a "token_count" event after each answer, with the limits its service just reported. Only those events are
read, never your messages and never the sign-in. The layout is not a public interface: anything unexpected is no figure.
"""

import json
import os
import time
from datetime import datetime
from pathlib import Path

WINDOW = 5 * 3600  # the tokens of the last five hours, as for Claude
DAY = 24 * 60  # minutes: a longer window is the weekly one


def codex_folder():
    return Path(os.environ.get("CODEX_HOME") or Path.home() / ".codex").expanduser()


def window_message(limits, now):
    """The device's fields from one report of the limits. A window that has ended since is an empty one."""
    m = {}
    for place, usual in (("primary", 300), ("secondary", 7 * DAY)):
        window = limits.get(place)
        if not isinstance(window, dict) or not isinstance(window.get("used_percent"), (int, float)):
            continue
        short = "h5" if (window.get("window_minutes") or usual) <= DAY else "d7"
        used, reset = window["used_percent"], window.get("resets_at")
        if isinstance(reset, (int, float)):
            if reset <= now:
                used = 0
            else:
                m[short + "in"] = int(reset - now)
        m[short] = max(0, min(100, round(used)))
    return m


def fresh_tokens(usage):
    """What was read and written, without what came from the cache, which the Claude figure leaves out too."""
    return max(0, usage["input_tokens"] - usage.get("cached_input_tokens", 0)) + usage["output_tokens"]


class CodexLog:
    """Follows the session files and reads only what was added since last time."""

    def __init__(self):
        self.files = {}  # path -> [bytes read, tokens so far, [(time, tokens added)]]
        self.limits = (0, None)  # when they were reported, and what was said

    def read(self, now=None):
        """The message for Owly, or None when Codex has said nothing."""
        now = now or time.time()
        for path in self.recent(now):
            self.follow(path)
        since = now - WINDOW
        tokens = sum(n for _, _, added in self.files.values() for at, n in added if at >= since)
        said = window_message(self.limits[1], now) if self.limits[1] else {}
        return {**said, "tok": tokens} if said or tokens else None

    def recent(self, now):
        """The files of the last five hours; or, to know the limits at all, the newest one."""
        dated = []
        for path in (codex_folder() / "sessions").glob("*/*/*/rollout-*.jsonl"):
            try:
                dated.append((path.stat().st_mtime, path))
            except OSError:
                continue
        dated.sort()
        kept = [path for at, path in dated if at >= now - WINDOW] or [path for _, path in dated[-1:]]
        self.files = {path: about for path, about in self.files.items() if path in kept}
        return kept

    def follow(self, path):
        about = self.files.setdefault(path, [0, 0, []])
        try:
            with open(path, "rb") as f:
                f.seek(about[0])
                for line in f:
                    if not line.endswith(b"\n"):
                        break  # half written: it waits for next time
                    about[0] += len(line)
                    if b'"token_count"' in line:
                        self.count(line, about)
        except OSError:
            pass

    def count(self, line, about):
        try:
            record = json.loads(line)
            event = record["payload"]
            if event["type"] != "token_count":
                return
            at = datetime.fromisoformat(record["timestamp"].replace("Z", "+00:00")).timestamp()
            limits = event.get("rate_limits")
            # A model with an allowance of its own reports that under another name.
            plan = limits and limits.get("limit_id") in (None, "codex")
            if plan and at >= self.limits[0] and window_message(limits, at):
                self.limits = (at, limits)
            if event.get("info"):
                total = fresh_tokens(event["info"]["total_token_usage"])
                about[2].append((at, max(0, total - about[1])))  # the same total is reported more than once
                about[1] = total
        except (ValueError, KeyError, TypeError, AttributeError):
            pass
