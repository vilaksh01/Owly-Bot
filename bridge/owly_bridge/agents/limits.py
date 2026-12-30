# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Usage limits.

`claude -p /usage` is answered by Claude Code itself, without asking a model: it costs nothing and gives the figures
/usage shows on screen. Owly never reads the sign-in. If the CodexBar command line tool is installed (macOS:
steipete/CodexBar, Windows: Win-CodexBar), it also reports limits while no agent is running.
"""

import json
import os
import platform
import re
import shutil
import subprocess
import time
from datetime import datetime, timedelta
from pathlib import Path

from owly_bridge.agents.accounts import account_label
from owly_bridge.system import OS_NAME, output

MONTHS = ["jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"]


def claude_program():
    """The newest Claude Code here: on the PATH, installed for you, or inside an editor extension.
    An old one left behind by another installer would not know how to answer."""
    if os.environ.get("OWLY_CLAUDE"):
        return os.environ["OWLY_CLAUDE"]
    home, name = Path.home(), "claude.exe" if OS_NAME == "windows" else "claude"
    found = [shutil.which("claude"), home / ".claude" / "local" / name, home / ".local" / "bin" / name]
    for editor in (".vscode", ".vscode-insiders", ".cursor"):
        found += home.glob(f"{editor}/extensions/anthropic.claude-code-*/resources/native-binary/{name}")

    def version(program):
        said = output([str(program), "--version"], timeout=20) or ""
        return tuple(int(n) for n in re.findall(r"\d+", said)[:3])

    versions = [(version(p), str(p)) for p in found if p and Path(p).is_file()]
    best = max(versions, default=((), None))
    return best[1] if best[0] else None


def seconds_until(text, now=None):
    """Seconds to "Dec 20 at 3:10pm", "Dec 23 at 3pm" or "3:10pm", in this computer's time."""
    found = re.search(r"(?:([A-Z][a-z]{2}) (\d{1,2}),? (?:at )?)?(\d{1,2})(?::(\d\d))?\s*([ap]m)", text)
    if not found:
        return None
    month, day, hour, minute, half = found.groups()
    now = now or datetime.now()
    try:
        when = now.replace(
            hour=int(hour) % 12 + (12 if half == "pm" else 0), minute=int(minute or 0), second=0, microsecond=0
        )
        if month:
            when = when.replace(month=MONTHS.index(month.lower()) + 1, day=int(day))
            if (when - now).days < -1:
                when = when.replace(year=when.year + 1)
        elif when <= now:
            when += timedelta(days=1)
    except ValueError:
        return None
    return max(0, int((when - now).total_seconds()))


def parse_usage(text, now=None):
    """The 5 hour and weekly figures out of what /usage says."""
    limits = {}
    for short, title in (("h5", r"Current session"), ("d7", r"Current week \(all models\)")):
        found = re.search(title + r":\s*(\d+(?:\.\d+)?)% used([^\n]*)", text)
        if not found:
            continue
        limits[short] = max(0, min(100, round(float(found[1]))))
        left = seconds_until(found[2], now) if "reset" in found[2] else None
        if left is not None:
            limits[short + "in"] = left
    return limits


def claude_usage(program, folder):
    """The limits of the account signed in to this folder: a dict, empty when it has none to give,
    or None when this Claude Code would put the question to a model instead."""
    quiet = Path.home() / ".owly"
    env = {
        k: v
        for k, v in os.environ.items()
        if k not in ("CLAUDECODE", "CLAUDE_CODE_ENTRYPOINT", "CLAUDE_CODE_SSE_PORT", "CLAUDE_CONFIG_DIR")
    }
    if folder != Path.home() / ".claude":
        env["CLAUDE_CONFIG_DIR"] = str(folder)
    try:
        quiet.mkdir(exist_ok=True)
        settings = quiet / "usage-settings.json"  # so asking does not look like a session of yours
        settings.write_text('{"disableAllHooks": true}', encoding="utf-8")
        done = subprocess.run(
            [
                program,
                "-p",
                "/usage",
                "--output-format",
                "json",
                "--settings",
                str(settings),
                "--no-session-persistence",
            ],
            cwd=quiet,
            env=env,
            stdin=subprocess.DEVNULL,
            capture_output=True,
            encoding="utf-8",
            errors="replace",
            timeout=60,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            check=False,
        )
        answer = json.loads(done.stdout)
        if answer.get("num_turns") != 0:
            return None
        return parse_usage(str(answer.get("result", "")))
    except (OSError, ValueError, AttributeError, subprocess.TimeoutExpired):
        return {}


def codexbar_window(window):
    """(percent used, seconds until reset) from one rate window in either dialect."""
    if not isinstance(window, dict) or window.get("isSyntheticPlaceholder"):
        return None, None
    used = window.get("usedPercent", window.get("used_percent"))
    if not isinstance(used, (int, float)):
        return None, None
    left = None
    reset = window.get("resetsAt", window.get("resets_at"))
    if isinstance(reset, str):
        try:
            left = max(0, int(datetime.fromisoformat(reset.replace("Z", "+00:00")).timestamp() - time.time()))
        except ValueError:
            pass
    return max(0, min(100, round(used))), left


def codexbar_message(text, provider, account):
    try:
        records = json.loads(text)
    except ValueError:
        return None
    for record in records if isinstance(records, list) else [records]:
        if (
            not isinstance(record, dict)
            or record.get("error")
            or str(record.get("provider", provider)).lower() != provider
        ):
            continue
        usage = record.get("usage")
        if not isinstance(usage, dict):
            continue
        m = {"cmd": "usage", "agent": provider, "acct": account}
        for name, short in (("primary", "h5"), ("secondary", "d7")):
            used, left = codexbar_window(usage.get(name))
            if used is not None:
                m[short] = used
            if left is not None:
                m[short + "in"] = left
        return m if len(m) > 3 else None
    return None


def codexbar_read(tool, provider):
    how = ["-p", provider, "--json"] if platform.system() == "Windows" else ["--provider", provider, "--format", "json"]
    try:
        done = subprocess.run([tool, "usage", *how], capture_output=True, text=True, timeout=60, check=False)
    except (OSError, subprocess.TimeoutExpired):
        return None
    # It can exit with an error and still print a usable answer.
    return codexbar_message(done.stdout, provider, account_label(provider, None))
