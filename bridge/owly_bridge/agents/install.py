# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Adding Owly's hooks to an agent's settings, and taking them out. What was there stays, and a backup is kept."""

import json
import os
import platform
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

from owly_bridge.agents.accounts import claude_accounts
from owly_bridge.system import program


def hook_report(folder):
    """What Owly has installed in one Claude folder: (events with a hook, events missing, programs that are gone)."""
    try:
        hooks = json.loads((Path(folder) / "settings.json").read_text(encoding="utf-8")).get("hooks", {})
    except (OSError, ValueError, AttributeError):
        return [], list(CLAUDE_EVENTS), []
    have, gone = [], []
    for event, groups in hooks.items():
        for group in groups if isinstance(groups, list) else []:
            for handler in group.get("hooks", []) if isinstance(group, dict) else []:
                if not is_ours(handler):
                    continue
                have.append(event)
                for path in [handler.get("command", "").split(" ")[0].strip('"&')] + list(handler.get("args", [])[:1]):
                    whole = path.startswith(("/", "~")) or path[1:3] in (":\\", ":/")
                    if whole and not Path(path).expanduser().exists() and path not in gone:
                        gone.append(path)
    return sorted(set(have)), [e for e in claude_events() if e not in have], gone


CLAUDE_EVENTS = [
    "SessionStart",
    "UserPromptSubmit",
    "PreToolUse",
    "PermissionRequest",
    "PostToolUse",
    "TaskCreated",
    "TaskCompleted",
    "Notification",
    "Stop",
    "StopFailure",
    "SessionEnd",
]
# Helpers, a failed step and making room: added only when Claude Code is known to be recent enough, since
# an event it does not know may make it refuse the whole settings file.
CLAUDE_NEWER = ["SubagentStart", "SubagentStop", "PostToolUseFailure", "PreCompact"]
NEWER_FROM = (2, 1, 0)


def claude_version():
    """Claude Code's version as a tuple, or None if it is not on the PATH or says something else."""
    program = shutil.which("claude")
    for place in (
        "~/.claude/local/claude",
        "~/.local/bin/claude",
    ):  # the installers' own places: often an alias, not on the PATH
        program = program or (str(Path(place).expanduser()) if Path(place).expanduser().exists() else None)
    try:
        said = (
            subprocess.run([program, "--version"], capture_output=True, text=True, timeout=10, check=False).stdout
            if program
            else ""
        )
    except (OSError, subprocess.SubprocessError):
        return None
    found = re.match(r"(\d+)\.(\d+)\.(\d+)", said.strip())
    return tuple(int(n) for n in found.groups()) if found else None


def claude_events():
    version = claude_version()
    return CLAUDE_EVENTS + (CLAUDE_NEWER if version and version >= NEWER_FROM else [])


CODEX_EVENTS = ["SessionStart", "UserPromptSubmit", "PermissionRequest", "PostToolUse", "Stop", "SessionEnd"]


def shell_command(*parts):
    parts = [str(p).replace("\\", "/") for p in parts]
    text = " ".join(f'"{p}"' if " " in p else p for p in parts)
    if platform.system() == "Windows" and text.startswith('"') and not shutil.which("bash"):
        text = "& " + text  # PowerShell needs this before a quoted program path
    return text


def is_ours(entry):
    return "owly.py" in json.dumps(entry)


def run_install(args):
    if args.agent != "claude":
        base = args.config_dir or os.environ.get("CODEX_HOME") or Path.home() / ".codex"
        install_into(args, Path(base).expanduser() / "hooks.json", CODEX_EVENTS)
        return
    if args.config_dir or args.account:  # one named folder
        folders = [args.config_dir or os.environ.get("CLAUDE_CONFIG_DIR") or Path.home() / ".claude"]
    else:  # every account on this computer
        folders = [folder for folder, _ in claude_accounts()] or [Path.home() / ".claude"]
    for folder in folders:
        install_into(args, Path(folder).expanduser() / "settings.json", claude_events())


def install_into(args, path, events):
    script = program()

    settings = {}
    if path.exists():
        settings = json.loads(path.read_text(encoding="utf-8") or "{}")
        backup = path.with_name(path.name + f".before-owly-{int(time.time())}")
        shutil.copy2(path, backup)
        print("backup:", backup)

    hooks = settings.setdefault("hooks", {})
    for event in events:
        groups = [g for g in hooks.get(event, []) if not is_ours(g)]
        if not args.uninstall:
            extra = ["hook", args.agent]
            if args.account:
                extra += ["--account", args.account]
            if args.agent == "claude":
                extra += ["--wait", str(args.wait)]
                handler = {"type": "command", "command": sys.executable, "args": [str(script), *extra]}
            else:
                handler = {"type": "command", "command": shell_command(sys.executable, script, *extra)}
            # these two can wait for your answer on the device
            handler["timeout"] = args.wait + 15 if event in ("PermissionRequest", "PreToolUse") else 5
            groups.append({"hooks": [handler]})
        if groups:
            hooks[event] = groups
        else:
            hooks.pop(event, None)

    if args.agent == "claude":
        current = settings.get("statusLine")
        if args.uninstall:
            if current and is_ours(current):
                del settings["statusLine"]
                print("status line removed; restore an earlier one from the backup if you had it")
        elif not current or is_ours(current):
            extra = ["statusline"] + (["--account", args.account] if args.account else [])
            settings["statusLine"] = {"type": "command", "command": shell_command(sys.executable, script, *extra)}
        else:
            print("You already have a status line, so usage limits are not wired up. To add them,")
            print("set statusLine.command to:")
            print(" ", shell_command(sys.executable, script, "statusline", "--wrap", current.get("command", "")))

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    print(("removed from " if args.uninstall else "installed into ") + str(path))
    if args.agent == "codex" and not args.uninstall:
        print("In Codex, run /hooks once and trust the new hooks.")
