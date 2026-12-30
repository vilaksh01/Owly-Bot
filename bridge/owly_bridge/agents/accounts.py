# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Which Claude accounts this computer is signed in to, and what to call each on a small screen."""

import json
import os
import re
from pathlib import Path


def claude_accounts(extra=()):
    """Every Claude folder on this computer with a signed-in account: [(folder, email)].

    Looks at ~/.claude, ~/.claude-*, CLAUDE_CONFIG_DIR, OWLY_CLAUDE_DIRS (a list of folders) and
    folders a hook has reported. Only the account's email address is read; never its tokens."""
    home = Path.home()
    places = [(home / ".claude", home / ".claude.json")]  # the default keeps its file beside it
    others = [
        os.environ.get("CLAUDE_CONFIG_DIR"),
        *extra,
        *os.environ.get("OWLY_CLAUDE_DIRS", "").split(os.pathsep),
        *sorted(home.glob(".claude-*")),
        *sorted(home.glob(".claude_*")),
    ]
    for folder in others:
        if folder:
            folder = Path(folder).expanduser()
            places.append((folder, folder / ".claude.json"))
    found, seen = [], set()
    for folder, path in places:
        if folder in seen:
            continue
        seen.add(folder)
        try:  # an unofficial file layout, so failure is harmless
            email = json.loads(path.read_text(encoding="utf-8"))["oauthAccount"]["emailAddress"]
        except (OSError, ValueError, KeyError, TypeError):
            continue
        if isinstance(email, str) and "@" in email:
            found.append((folder, email))
    return found


def account_names(emails):
    """A name short enough for the device: the first word before the @, with the domain added
    where two accounts would share it."""

    def first(email):
        user = email.split("@")[0]
        return re.split(r"[.+_]", user)[0] or user

    names = {}
    for email in emails:
        user, domain = email.split("@", 1)
        others = [other for other in emails if other != email]
        name = first(email)
        if any(first(other) == name for other in others):
            name = f"{name[:9]}@{domain.split('.')[0]}"
            if any(f"{first(o)[:9]}@{o.split('@', 1)[1].split('.')[0]}" == name for o in others):
                name = user
        names[email] = name[:16]
    return names


def account_label(agent, given):
    if given:
        return given[:16]
    if agent == "claude":
        # Follows /login switches.
        base = os.environ.get("CLAUDE_CONFIG_DIR")
        accounts = claude_accounts()
        here = Path(base).expanduser() if base else Path.home() / ".claude"
        for folder, email in accounts:
            if folder == here:
                return account_names([e for _, e in accounts])[email]
    return "default"
