# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What an agent's session is doing, as Owly shows it, and reporting it from any program."""

import os
import platform
import subprocess
import sys
import uuid

from owly_bridge.agents.accounts import account_label
from owly_bridge.client import to_daemon
from owly_bridge.system import HOST
from owly_bridge.text import one_line


def agent_message(agent, account, sid, state, msg=None):
    m = {"cmd": "agent", "agent": agent, "acct": account, "host": HOST, "sid": sid, "state": state}
    if msg is not None:
        m["msg"] = msg[:60]
    return m


def activity(tool, tool_input):
    """A few words for what the agent is about to do, shown live on the device."""
    name = os.path.basename(str(tool_input.get("file_path") or tool_input.get("notebook_path") or ""))
    if tool == "Bash":
        words = str(tool_input.get("description") or "").strip()
        if not words:
            command = str(tool_input.get("command") or "").split()
            words = "Running " + os.path.basename(command[0]) if command else "Running a command"
        return words[:48]
    if tool in ("Edit", "Write", "NotebookEdit"):
        return f"Editing {name}"[:48]
    if tool == "Read":
        return f"Reading {name}"[:48]
    if tool in ("Grep", "Glob"):
        return "Searching the code"
    if tool in ("WebFetch", "WebSearch"):
        return "Searching the web"
    if tool in ("Agent", "Task"):
        return "Running a helper"
    return f"Using {tool}"[:48]


def todo_progress(todos):
    """How far down its own to-do list the agent is, or None."""
    if not isinstance(todos, list):
        return None
    items = [t for t in todos if isinstance(t, dict)]
    if not items:
        return None
    now = next((t for t in items if t.get("status") == "in_progress"), {})
    return {
        "done": sum(t.get("status") == "completed" for t in items),
        "of": len(items),
        "now": one_line(now.get("activeForm") or now.get("content"), 48),
    }


def run_wrap(args):
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command:
        sys.exit("usage: owly.py wrap --agent NAME -- COMMAND ...")
    sid = uuid.uuid4().hex[:12]
    account = account_label(args.agent, args.account)
    label = os.path.basename(os.getcwd())
    to_daemon(agent_message(args.agent, account, sid, "running", label))
    code = 1
    try:
        code = subprocess.call(command, shell=platform.system() == "Windows")
    finally:
        to_daemon(agent_message(args.agent, account, sid, "done", label if code == 0 else f"{label}: exit {code}"))
    sys.exit(code)


def run_send(args):
    to_daemon(
        agent_message(args.agent, account_label(args.agent, args.account), args.sid or args.agent, args.state, args.msg)
    )
