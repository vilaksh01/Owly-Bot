# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Reading a Claude Code session's transcript: the model, how full it is, the last words, and whether you stopped it."""

import json
import os
import re
import time
from datetime import datetime
from pathlib import Path


def model_name(model):
    """ "claude-sonnet-5-5" -> "Sonnet 5.5"."""
    found = re.match(r"claude-([a-z]+)-(\d+)(?:-(\d{1,2}))?(?!\d)", str(model or ""))
    if not found:
        return str(model or "")[:16]
    family, major, minor = found.groups()
    return f"{family.title()} {major}" + (f".{minor}" if minor else "")


def context_of(path):
    """The model and how many thousand tokens the conversation holds, read from the end of the
    transcript. The layout is not a public interface, so anything unexpected gives nothing."""
    try:
        with open(path, "rb") as f:
            f.seek(0, os.SEEK_END)
            f.seek(max(0, f.tell() - 200_000))
            lines = f.read().decode("utf-8", "replace").splitlines()
    except (OSError, TypeError):
        return {}
    for line in reversed(lines):
        try:
            record = json.loads(line)
            message = record["message"]
            used = message["usage"]
            total = sum(
                used.get(k) or 0 for k in ("input_tokens", "cache_read_input_tokens", "cache_creation_input_tokens")
            )
        except (ValueError, KeyError, TypeError, AttributeError):
            continue
        if total and not record.get("isSidechain"):
            return {"model": model_name(message.get("model")), "ctxk": round(total / 1000)}
    return {}


def last_said(path):
    """The last thing the assistant wrote to you, from the end of the transcript: Claude Code keeps
    each message there as it goes. "" if there is none or the layout has changed."""
    try:
        with open(path, "rb") as f:
            f.seek(0, os.SEEK_END)
            f.seek(max(0, f.tell() - 120_000))
            lines = f.read().decode("utf-8", "replace").splitlines()
    except (OSError, TypeError):
        return ""
    for line in reversed(lines):
        try:
            record = json.loads(line)
            you = record.get("type") == "user" and not record.get("toolUseResult")
            if you and isinstance(record["message"]["content"], str):
                return ""  # nothing said since you last asked
            if record.get("type") != "assistant" or record.get("isSidechain"):
                continue
            for part in reversed(record["message"]["content"]):
                if part.get("type") == "text" and str(part.get("text", "")).strip():
                    return str(part["text"])
        except (ValueError, KeyError, TypeError, AttributeError):
            continue
    return ""


class TokenMeter:
    """Tokens each Claude folder used in the last five hours, from its transcripts. Reads only
    what was added since last time."""

    WINDOW = 5 * 3600

    def __init__(self):
        self.files = {}  # path -> (bytes read, {message id: (time, tokens)})

    def total(self, folder):
        since, total, counted = time.time() - self.WINDOW, 0, set()
        for path in Path(folder).glob("projects/**/*.jsonl"):
            try:
                if path.stat().st_mtime < since:
                    self.files.pop(path, None)
                    continue
                offset, messages = self.files.get(path, (0, {}))
                with open(path, "rb") as f:
                    f.seek(offset)
                    new = f.read()
            except OSError:
                continue
            whole = new.rfind(b"\n") + 1  # a half-written last line waits for next time
            for line in new[:whole].splitlines():
                try:
                    record = json.loads(line)
                    message = record["message"]
                    used = message["usage"]
                    at = datetime.fromisoformat(record["timestamp"].replace("Z", "+00:00")).timestamp()
                    tokens = sum(
                        used.get(k) or 0 for k in ("input_tokens", "output_tokens", "cache_creation_input_tokens")
                    )
                    messages[message["id"]] = (at, tokens)  # one reply is logged several times
                except (ValueError, KeyError, TypeError, AttributeError):
                    continue
            self.files[path] = (offset + whole, messages)
            for key, (at, tokens) in messages.items():
                if at >= since and key not in counted:
                    counted.add(key)
                    total += tokens
        return total


INTERRUPTED = "[Request interrupted"


def was_interrupted(path):
    """True when the last thing in the transcript is you stopping the turn with Esc. That ends it
    without a Stop event, so the session would look busy until the device forgot it. The layout is
    not a public interface: anything unexpected says no, and Owly shows what it did before."""
    try:
        with open(path, "rb") as f:
            f.seek(0, os.SEEK_END)
            f.seek(max(0, f.tell() - 60_000))
            lines = f.read().decode("utf-8", "replace").splitlines()
    except (OSError, TypeError):
        return False
    for line in reversed(lines):
        try:
            record = json.loads(line)
            if record.get("type") not in ("user", "assistant") or record.get("isSidechain"):
                continue
            if record["type"] == "assistant":
                return False
            content = record["message"]["content"]
            parts = content if isinstance(content, list) else [{"type": "text", "text": content}]
            return any(
                isinstance(p, dict) and p.get("type") == "text" and str(p.get("text", "")).startswith(INTERRUPTED)
                for p in parts
            )
        except (ValueError, KeyError, TypeError, AttributeError):
            continue
    return False
