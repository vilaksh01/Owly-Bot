# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The deck: your own actions.

The device can only choose among these; what each one does is decided here, on the computer. An entry in
~/.owly/actions.json has a "label", an "icon" and one of:

    "keys": "mod+shift+o"    a shortcut for the app in front ("mod" is Cmd on a Mac, Ctrl elsewhere);
                             a list presses several in turn
    "type": "continue"       types the text, then Return
    "when": [{"app": "code|cursor", "keys": "mod+shift+esc"}]
                             the same key does different things in different apps: the first rule whose "app"
                             (a pattern) matches the app in front replaces the entry's own keys or text
    "run":  ["git", ...]     runs a command and sends the end of its output back to the device
    "open": "teams"          starts an app: teams, outlook, calculator, browser, files, vscode,
                             or any app name, path or address of your own
"""

import json
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

from owly_bridge.desk.keys import checked, keys_allowed, keys_help, press, responsible_app, type_text
from owly_bridge.system import HOST, OS_NAME, foreground_app

# The only things the device may ask this computer to do.
ACTIONS = {
    "lock": {
        "mac": ["pmset", "displaysleepnow"],
        "windows": ["rundll32.exe", "user32.dll,LockWorkStation"],
        "linux": ["loginctl", "lock-session"],
    },
}


def do_action(name):
    command = ACTIONS.get(name, {}).get(OS_NAME)
    if command:
        try:
            subprocess.Popen(command)
        except OSError as error:
            print("could not", name, "-", error)


ACTIONS_FILE = Path(os.environ.get("OWLY_ACTIONS", Path.home() / ".owly" / "actions.json"))
MAX_ACTIONS = 30  # five pages of six on the device
# A new chat is mod+shift+o on the Claude and ChatGPT websites and apps. In VS Code that is "Go to Symbol", which
# types an @, so there it opens Claude Code in a new tab (mod+shift+esc); in a terminal it clears the session.
EDITORS = r"\b(code|cursor|windsurf|vscodium)\b|visual studio code"
TERMINALS = (
    r"terminal|iterm|warp|ghostty|kitty|alacritty|wezterm|konsole|xterm|tilix|hyper|powershell|"
    r"cmd\.exe|command prompt"
)
NEW_CHAT = {"when": [{"app": EDITORS, "keys": "mod+shift+esc"}, {"app": TERMINALS, "type": "/clear"}]}
# What older versions wrote, and what replaces it when the file still holds it unchanged.
OLD_STARTERS = [({"label": "New chat", "icon": "new", "keys": "mod+shift+o"}, NEW_CHAT)]


def starter_actions():
    """Five pages of six: AI chats and agents, everyday shortcuts, code (VS Code's keys), meetings,
    apps to open."""
    screenshot = {"mac": "cmd+shift+4", "windows": "win+shift+s", "linux": "print"}[OS_NAME]
    redo = "ctrl+y" if OS_NAME == "windows" else "mod+shift+z"
    format_ = "ctrl+shift+i" if OS_NAME == "linux" else "shift+alt+f"  # VS Code: Format Document
    pages = [
        [
            ("Accept", "ok", "enter"),
            ("Stop", "stop", "esc"),
            ("Mode", "mode", "shift+tab"),
            ("Continue", "play", None),
            ("Paste + send", "paste", ["mod+v", "enter"]),
            ("New chat", "new", "mod+shift+o"),
        ],
        [
            ("Copy", "copy", "mod+c"),
            ("Paste", "paste", "mod+v"),
            ("Screenshot", "image", screenshot),
            ("Undo", "undo", "mod+z"),
            ("Redo", "mode", redo),
            ("Save", "save", "mod+s"),
        ],
        [
            ("Run", "play", "f5"),
            ("Stop run", "stop", "shift+f5"),
            ("Terminal", "keyboard", "ctrl+`"),
            ("Format", "edit", format_),
            ("Search", "eye", "mod+shift+f"),
            ("Commands", "list", "mod+shift+p"),
        ],
        # The meeting app has to be in front. Teams, then Google Meet, then Zoom.
        [
            ("Teams mic", "stop", "mod+shift+m"),
            ("Teams camera", "eye", "mod+shift+o"),
            ("Teams leave", "lock", "mod+shift+h"),
            ("Meet mic", "stop", "mod+d"),
            ("Meet camera", "eye", "mod+e"),
            ("Zoom mic", "stop", "cmd+shift+a" if OS_NAME == "mac" else "alt+a"),
        ],
    ]
    actions = []
    for label, icon, keys in (key for page in pages for key in page):
        entry = {"label": label, "icon": icon}
        entry.update({"keys": keys} if keys else {"type": "continue"})
        entry.update(NEW_CHAT if label == "New chat" else {})
        actions.append(entry)
    for label, icon, app in APP_PAGE:
        actions.append({"label": label, "icon": icon, "open": app})
    return actions


APP_PAGE = [
    ("Teams", "chat", "teams"),
    ("Outlook", "mail", "outlook"),
    ("Calculator", "calc", "calculator"),
    ("Browser", "web", "browser"),
    ("Files", "folder", "files"),
    ("VS Code", "code", "vscode"),
]
# What to try, in order, to open the apps known by name. On a Mac a plain name means `open -a`.
APPS = {
    "mac": {
        "teams": ["Microsoft Teams"],
        "outlook": ["Microsoft Outlook", "Mail"],
        "calculator": ["Calculator"],
        "browser": ["https://www.google.com"],
        "files": ["Finder"],
        "vscode": ["Visual Studio Code"],
    },
    "windows": {
        "teams": ["msteams:"],
        "outlook": ["outlook.exe", "olk.exe", "mailto:"],
        "calculator": ["calc.exe"],
        "browser": ["https://www.google.com"],
        "files": ["explorer.exe"],
        "vscode": ["vscode:"],
    },
    "linux": {
        "teams": ["teams-for-linux", "teams", "https://teams.microsoft.com"],
        "outlook": ["thunderbird", "evolution", "https://outlook.office.com"],
        "calculator": ["gnome-calculator", "kcalc", "galculator"],
        "browser": ["https://www.google.com"],
        "files": ["nautilus", "dolphin", "thunar"],
        "vscode": ["code"],
    },
}


def is_address(target):
    return bool(re.match(r"[a-z][a-z0-9+.-]+:", target, re.IGNORECASE))  # not a drive letter like C:


def open_app(name):
    """Start an app. Returns "" on success, else what to tell the user."""
    for target in APPS[OS_NAME].get(name.lower(), [name]):
        try:
            if OS_NAME == "windows":
                os.startfile(target)  # apps, files and addresses alike
            elif OS_NAME == "mac":
                plain = not is_address(target) and not target.startswith(("/", "~"))
                checked(["open", "-a", target] if plain else ["open", os.path.expanduser(target)])
            else:
                program = shutil.which(target)
                if not program and not is_address(target) and not os.path.exists(os.path.expanduser(target)):
                    continue
                subprocess.Popen(
                    [program] if program else ["xdg-open", os.path.expanduser(target)],
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                    start_new_session=True,
                )
            return ""
        except (OSError, subprocess.TimeoutExpired) as error:
            print("open:", target, "-", error)
    return f"Could not open {name} on {HOST}"[:120]


def upgraded(entries):
    """Entries that are still exactly what an older version wrote get what it should have written; anything you
    changed stays as it is."""

    def now(entry):
        return next(({**entry, **extra} for old, extra in OLD_STARTERS if entry == old), entry)

    return [now(entry) for entry in entries]


def load_actions():
    """Read ~/.owly/actions.json, writing a starter file the first time."""
    try:
        if not ACTIONS_FILE.exists():
            ACTIONS_FILE.parent.mkdir(parents=True, exist_ok=True)
            ACTIONS_FILE.write_text(json.dumps(starter_actions(), indent=2) + "\n")
        entries = json.loads(ACTIONS_FILE.read_text())
        entries = upgraded(entries)
        return [
            e
            for e in entries
            if e.get("label")
            and (
                isinstance(e.get("run"), (list, str))
                or isinstance(e.get("keys"), (list, str))
                or isinstance(e.get("type"), str)
                or isinstance(e.get("open"), str)
            )
        ][:MAX_ACTIONS]
    except (OSError, ValueError, AttributeError) as error:
        print("actions.json:", error)
        return []


def in_front(action):
    """The action as it applies to the app in front: the first "when" rule that matches replaces the keys or text."""
    for rule in action.get("when") or []:
        try:
            if isinstance(rule, dict) and re.search(str(rule.get("app", "")), foreground_app() or "", re.IGNORECASE):
                rest = {k: v for k, v in action.items() if k not in ("keys", "type", "when")}
                return {**rest, **{k: v for k, v in rule.items() if k in ("keys", "type")}}
        except re.error as error:
            print("actions.json: the pattern", rule.get("app"), "-", error)
    return action


def send_keys(action):
    """Returns "" on success, else what to tell the user."""
    if not keys_allowed():
        return keys_help()  # trying anyway would bring up the system's prompt on every tap
    action = in_front(action)
    try:
        if "type" in action:
            type_text(str(action["type"])[:200])
        else:
            keys = action["keys"]
            for spec in keys if isinstance(keys, list) else [keys]:
                press(spec)
                time.sleep(0.08)
        return ""
    except (OSError, subprocess.TimeoutExpired, KeyError, ValueError) as error:
        print("keys:", error)
        if OS_NAME == "mac" and ("not allowed" in str(error) or "1002" in str(error)):
            return keys_help()
        if OS_NAME == "mac" and ("-1743" in str(error) or "not authorized" in str(error).lower()):
            return f"Mac Settings > Privacy & Security > Automation: let {responsible_app()} control System Events"
        return str(error)[:120]


def run_custom(action):
    """Run one of your actions and return the end of what it printed."""
    command = action["run"]
    try:
        done = subprocess.run(
            command,
            shell=isinstance(command, str),
            capture_output=True,
            text=True,
            errors="replace",
            timeout=action.get("timeout", 180),
            cwd=os.path.expanduser(action.get("cwd", "~")),
            check=False,
        )
        text = (done.stdout or done.stderr).strip()
        return text[-160:] if text else ("Done" if done.returncode == 0 else f"Failed ({done.returncode})")
    except (OSError, subprocess.TimeoutExpired) as error:
        return f"Did not finish: {error}"[:160]
