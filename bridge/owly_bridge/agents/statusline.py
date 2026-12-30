# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Claude Code's status line, which carries the limits, the model and how full a session is."""

import json
import os
import subprocess
import time

from owly_bridge.agents.accounts import account_label
from owly_bridge.agents.hooks import read_stdin
from owly_bridge.client import daemon_up, to_daemon


def usage_message(data, account):
    limits = data.get("rate_limits") or {}
    m = {"cmd": "usage", "agent": "claude", "acct": account}
    for name, short in (("five_hour", "h5"), ("seven_day", "d7")):
        window = limits.get(name) or {}
        if window.get("used_percentage") is not None:
            m[short] = round(window["used_percentage"])
        if window.get("resets_at"):
            m[short + "in"] = max(0, int(window["resets_at"] - time.time()))
    return m if len(m) > 3 else None


def meta_message(data):
    """The model and how full its context is, for one session."""
    m = {"cmd": "meta", "sid": str(data.get("session_id", ""))[:12]}
    model = (data.get("model") or {}).get("display_name")
    used = (data.get("context_window") or {}).get("used_percentage")
    if model:
        m["model"] = str(model)[:16]
    if used is not None:
        m["ctx"] = round(used)
    return m if m["sid"] and len(m) > 2 else None


def run_statusline(args):
    raw = read_stdin()
    try:
        data = json.loads(raw)
    except ValueError:
        return
    message = usage_message(data, account_label("claude", args.account))
    if message:
        to_daemon(message)
    meta = meta_message(data)
    if meta:
        to_daemon(meta)
    if args.wrap:  # keep the status line you already had
        subprocess.run(args.wrap, shell=True, input=raw, text=True, encoding="utf-8", errors="replace", check=False)
        return
    parts = [
        (data.get("model") or {}).get("display_name", ""),
        os.path.basename(str(data.get("cwd", "")).rstrip("/\\")),
    ]
    if message:
        parts += [f"{label} {message[key]}%" for label, key in (("5h", "h5"), ("7d", "d7")) if key in message]
    if not daemon_up():
        parts.append("Owly off")  # the hooks have nobody to tell: owly.py doctor says why
    print(" | ".join(p for p in parts if p))
