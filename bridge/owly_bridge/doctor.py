# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""`owly.py doctor`: what works, what does not, and the command that fixes it."""

import sys
from pathlib import Path

from owly_bridge.agents.accounts import claude_accounts
from owly_bridge.agents.install import claude_events, claude_version, hook_report
from owly_bridge.autostart import autostart_path
from owly_bridge.client import daemon_up


def run_doctor(args):
    """Says what works and what does not, with the command that fixes each. No secrets are read."""
    bad = []

    def check(ok, text, fix=""):
        print(("ok    " if ok else "FIX   ") + text)
        if not ok:
            bad.append(text)
            if fix:
                print("      " + fix)

    import importlib.util

    check(
        importlib.util.find_spec("bleak") is not None,
        "Bluetooth library",
        "Run the install script again, or: " + sys.executable + " -m pip install bleak",
    )
    check(
        daemon_up(),
        "The bridge is running",
        "Start it with: owly.py run   (and: owly.py autostart, to start it when you sign in)",
    )
    check(autostart_path().exists(), "It starts when you sign in", "Run: owly.py autostart")
    check((Path.home() / ".owly/device.json").exists(), "Your Owly is chosen", "Run: owly.py device")
    version = claude_version()
    if version:
        print("ok    Claude Code " + ".".join(map(str, version)))
    else:
        print("      Claude Code is not on the PATH, so its version is not known")
    folders = [folder for folder, _ in claude_accounts()] or [Path.home() / ".claude"]
    for folder in folders:
        have, missing, gone = hook_report(folder)
        name = str(folder).replace(str(Path.home()), "~")
        check(
            bool(have) and not missing and not gone,
            f"Claude hooks in {name} ({len(have)} of {len(claude_events())})",
            "Run: owly.py install claude"
            + (f"   (missing: {', '.join(missing)})" if missing and have else "")
            + (f"   (not found: {', '.join(gone)})" if gone else ""),
        )
    print("Everything works." if not bad else f"{len(bad)} to fix.")
    sys.exit(1 if bad else 0)
