#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Owly bridge: connects the AI agents on this computer (macOS, Windows, Linux) to Owly.
Made by Sumit (vilaksh01), https://github.com/vilaksh01/Owly-Bot

  owly.py run                      keep the Bluetooth link open (leave it running)
  owly.py autostart                start "run" automatically when you log in
  owly.py notify --app CI --title "Build" --body "passed"   put a message in the inbox
  owly.py install claude|codex     add hooks to that agent's settings
  owly.py send --agent x --state waiting --msg "..."     anything can report
  owly.py wrap --agent aider -- aider                    wrap any command-line agent

Only "run" needs the bleak package. The hook commands use the standard library.
"""
import argparse
import asyncio
import calendar
import ctypes
import getpass
import hashlib
import json
import math
import re
import os
import platform
import shutil
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
from datetime import datetime, timedelta
from pathlib import Path

PORT = int(os.environ.get("OWLY_PORT", "47800"))
NUS_RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
NUS_TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
HOST = os.environ.get("OWLY_HOST", socket.gethostname().split(".")[0])[:32]
OS_NAME = {"Darwin": "mac", "Windows": "windows"}.get(platform.system(), "linux")

# The only things the device may ask this computer to do.
ACTIONS = {
    "lock": {"mac": ["pmset", "displaysleepnow"],
             "windows": ["rundll32.exe", "user32.dll,LockWorkStation"],
             "linux": ["loginctl", "lock-session"]},
}


def to_clipboard(text):
    tools = {"mac": [["pbcopy"]], "windows": [["clip"]],
             "linux": [["wl-copy"], ["xclip", "-selection", "clipboard"]]}[OS_NAME]
    for command in tools:
        if shutil.which(command[0]):
            # Windows' clip reads UTF-16; the others take UTF-8 whatever the locale says.
            data = text.encode("utf-16" if OS_NAME == "windows" else "utf-8", "replace")
            return subprocess.run(command, input=data).returncode == 0
    print("no clipboard tool found (install wl-clipboard or xclip)")
    return False


# ---------------------------------------------------------------- a session's project
# The folder always comes from the agent's own hooks, never from the device: it only says
# which session it means.
def changed_files(status):
    """{path: [kind, added, removed]} from `git status --porcelain -z`; the counts come later."""
    files, entries = {}, status.split("\0")
    while entries:
        entry = entries.pop(0)
        if len(entry) < 4:
            continue
        code, path = entry[:2], entry[3:]
        if "R" in code or "C" in code:
            entries.pop(0)  # the old name follows the new one
        kind = "new" if "?" in code or "A" in code else "gone" if "D" in code else "edit"
        files[path] = [kind, 0, 0]
    return files


def short_path(path):
    """The last folder and the name, in 30 characters."""
    name = "/".join(path.rstrip("/").split("/")[-2:]) + ("/" if path.endswith("/") else "")
    return name if len(name) <= 30 else "..." + name[-27:]


def git_changes(folder):
    """What is different from the last commit: counts, and the files that changed most."""
    # Nothing a repository configures may run just because its changes are being looked at.
    git = ["git", "-C", folder, "--no-optional-locks", "-c", "core.fsmonitor=false", "-c", "core.quotepath=off"]

    def ask(*command):
        try:
            done = subprocess.run(git + list(command), capture_output=True, timeout=5)
        except (OSError, subprocess.TimeoutExpired):
            return None
        return done.stdout.decode("utf-8", "replace") if done.returncode == 0 else None

    status = ask("status", "--porcelain", "-z", "--untracked-files=all")  # file by file
    if status is None:
        return {"error": "Not a git project"}
    files = changed_files(status)
    added = removed = 0
    # Without a first commit there is nothing to compare with, and the counts stay unknown.
    for row in (ask("diff", "--no-ext-diff", "--no-textconv", "--numstat", "-z", "HEAD") or "").split("\0"):
        parts = row.split("\t")
        if len(parts) == 3 and parts[0].isdigit() and parts[1].isdigit():
            plus, minus = int(parts[0]), int(parts[1])
            added, removed = added + plus, removed + minus
            if parts[2] in files:
                files[parts[2]][1:] = [plus, minus]
    most = sorted(files.items(), key=lambda item: -(item[1][1] + item[1][2]))[:8]
    return {"all": {path: (about[1], about[2]) for path, about in files.items()},
            "files": len(files), "add": added, "del": removed,
            "branch": (ask("branch", "--show-current") or "").strip()[:24],
            "list": [[short_path(path), *about] for path, about in most]}


# ---------------------------------------------------------------- which computer is in use
# Only how long since the last key or mouse movement; nothing about what was typed or clicked.
def idle_seconds():
    """Seconds since this computer was last touched, or None if the system will not say."""
    try:
        if OS_NAME == "mac":
            graphics = ctypes.CDLL("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics")
            since = graphics.CGEventSourceSecondsSinceLastEventType
            since.restype, since.argtypes = ctypes.c_double, [ctypes.c_int32, ctypes.c_uint32]
            return max(0.0, since(0, 0xFFFFFFFF))  # this session, any input
        if OS_NAME == "windows":
            class LastInput(ctypes.Structure):
                _fields_ = [("size", ctypes.c_uint), ("tick", ctypes.c_uint)]
            last = LastInput(ctypes.sizeof(LastInput), 0)
            if not ctypes.windll.user32.GetLastInputInfo(ctypes.byref(last)):
                return None
            return ((ctypes.windll.kernel32.GetTickCount() - last.tick) & 0xFFFFFFFF) / 1000
        if shutil.which("xprintidle"):
            said = output(["xprintidle"])
            return int(said) / 1000 if said.isdigit() else None
        said = output(["gdbus", "call", "--session", "--dest", "org.gnome.Mutter.IdleMonitor", "--object-path",
                       "/org/gnome/Mutter/IdleMonitor/Core", "--method", "org.gnome.Mutter.IdleMonitor.GetIdletime"])
        found = re.search(r"uint64 (\d+)", said)
        return int(found[1]) / 1000 if found else None
    except (OSError, AttributeError, ValueError):
        return None


# ---------------------------------------------------------------- the flow: what a session did
def flow_step(tool, tool_input):
    """[kind, name] for one step of the chain the device draws, or None for one not worth showing."""
    name = os.path.basename(str(tool_input.get("file_path") or tool_input.get("notebook_path") or ""))
    if tool == "Read":
        return ["read", name]
    if tool in ("Edit", "Write", "NotebookEdit"):
        return ["edit", name]
    if tool == "Bash":
        return ["run", activity(tool, tool_input)]
    if tool in ("Grep", "Glob"):
        return ["search", str(tool_input.get("pattern") or "")[:30]]
    if tool in ("WebFetch", "WebSearch"):
        return ["web", str(tool_input.get("query") or tool_input.get("url") or "")[:40]]
    if tool in ("Agent", "Task"):
        return ["helper", str(tool_input.get("description") or "")[:40]]
    return None


def add_step(steps, kind, name, now=None):
    """Add to the chain (oldest first), joining what belongs together."""
    now = now or time.time()
    last = steps[-1] if steps else None
    if last and last["kind"] == kind and (kind in ("read", "search", "web") or name in last["names"]):
        if name and name not in last["names"]:
            last["names"].append(name)
        last["times"] += 1
        last["at"] = now
    else:
        steps.append({"kind": kind, "names": [name] if name else [], "times": 1, "at": now})
    del steps[:-60]


def ago(seconds):
    if seconds < 60:
        return "now"
    if seconds < 3600:
        return f"{int(seconds // 60)}m"
    return f"{int(seconds // 3600)}h" if seconds < 172800 else f"{int(seconds // 86400)}d"


WORDS = ("ask", "say", "done", "wait")  # steps that are sentences: tap one to read it all


def step_words(step, lines):
    """The title and the detail of one step. lines: {file name: (added, removed)}."""
    kind, names = step["kind"], step["names"]
    first = names[0] if names else ""
    times = f"{step['times']} times" if step["times"] > 1 else ""
    if kind == "read":
        return (f"Read {first}", "") if len(names) == 1 else (f"Read {len(names)} files", ", ".join(names))
    if kind == "edit":
        plus, minus = lines.get(first, (0, 0))
        return f"Edited {first}", " \u00b7 ".join(filter(None, [times, f"+{plus} -{minus}" if plus or minus else ""]))
    if kind == "run":
        return first or "Ran a command", times
    if kind == "search":
        return "Searched", ", ".join(names)
    titles = {"web": "Looked on the web", "helper": "Sent a helper", "ask": "Prompt", "say": "Reply",
              "done": "Finished", "wait": "Needed input"}
    return titles.get(kind, kind), first


def flow_list(steps, lines=None, now=None, most=14):
    """Newest first: [kind, title, detail, how long ago]. lines: {path: (added, removed)} from git."""
    now = now or time.time()
    lines = {path.rpartition("/")[2]: counts for path, counts in (lines or {}).items()}
    out, full = [], set()
    for step in reversed(steps[-most:]):
        kind = step["kind"]
        title, detail = step_words(step, lines)
        room = 200 if kind in WORDS and kind not in full else 60
        full.add(kind)
        out.append([kind, one_line(title, 70), one_line(detail, room), ago(now - step["at"])])
    return out


def git_log(folder, most=8):
    """The last commits, newest first: [short hash, subject, how long ago, branch or tag]."""
    try:
        done = subprocess.run(["git", "-C", folder, "--no-optional-locks", "-c", "core.fsmonitor=false",
                               "log", "--no-show-signature", f"-{most}", "--format=%h%x1f%s%x1f%ct%x1f%D"],
                              capture_output=True, timeout=5)
    except (OSError, subprocess.TimeoutExpired):
        return []
    rows = []
    for line in done.stdout.decode("utf-8", "replace").splitlines() if done.returncode == 0 else []:
        parts = line.split("\x1f")
        if len(parts) == 4 and parts[2].isdigit():
            ref = parts[3].split(",")[0].replace("HEAD -> ", "").strip()
            rows.append([parts[0], one_line(parts[1], 72), ago(time.time() - int(parts[2])), ref[:16]])
    return rows


def open_project(folder):
    """Show the project in VS Code, or in the file manager. Returns a problem, or None."""
    if not os.path.isdir(folder):
        return "That folder is not there"
    editor = shutil.which("code")
    # On Windows "code" is a batch file, and the shell behind it reads these as commands.
    if editor and not (OS_NAME == "windows" and any(c in folder for c in '&|<>^%"')):
        command = [editor, folder]
    elif OS_NAME == "windows":
        os.startfile(folder)
        return None
    else:
        command = ["open" if OS_NAME == "mac" else "xdg-open", folder]
    try:
        subprocess.Popen(command)
    except OSError:
        return "Could not open it"
    return None


def do_action(name):
    command = ACTIONS.get(name, {}).get(OS_NAME)
    if command:
        try:
            subprocess.Popen(command)
        except OSError as error:
            print("could not", name, "-", error)


# ---------------------------------------------------------------- the deck: your own actions
# The device can only choose among these; what each one does is decided here, on the computer.
# An entry has a "label", an "icon" and one of:
#   "keys": "mod+shift+o"    a shortcut for the app in front ("mod" is Cmd on a Mac, Ctrl elsewhere);
#                            a list presses several in turn
#   "type": "continue"       types the text, then Return
#   "when": [{"app": "code|cursor", "keys": "mod+shift+esc"}]
#                            the same key does different things in different apps: the first rule whose "app"
#                            (a pattern) matches the app in front replaces the entry's own keys or text
#   "run":  ["git", ...]     runs a command and sends the end of its output back to the device
#   "open": "teams"          starts an app: teams, outlook, calculator, browser, files, vscode,
#                            or any app name, path or address of your own
ACTIONS_FILE = Path(os.environ.get("OWLY_ACTIONS", Path.home() / ".owly" / "actions.json"))
CONTROL_LIFE = 15 * 60  # seconds a stop or message waits for the session to take it
MAX_ACTIONS = 30  # five pages of six on the device


# A new chat is mod+shift+o on the Claude and ChatGPT websites and apps. In VS Code that is "Go to Symbol", which
# types an @, so there it opens Claude Code in a new tab (mod+shift+esc); in a terminal it clears the session.
EDITORS = r"\b(code|cursor|windsurf|vscodium)\b|visual studio code"
TERMINALS = (r"terminal|iterm|warp|ghostty|kitty|alacritty|wezterm|konsole|xterm|tilix|hyper|powershell|"
             r"cmd\.exe|command prompt")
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
        [("Accept", "ok", "enter"), ("Stop", "stop", "esc"), ("Mode", "mode", "shift+tab"),
         ("Continue", "play", None), ("Paste + send", "paste", ["mod+v", "enter"]), ("New chat", "new", "mod+shift+o")],
        [("Copy", "copy", "mod+c"), ("Paste", "paste", "mod+v"), ("Screenshot", "image", screenshot),
         ("Undo", "undo", "mod+z"), ("Redo", "mode", redo), ("Save", "save", "mod+s")],
        [("Run", "play", "f5"), ("Stop run", "stop", "shift+f5"), ("Terminal", "keyboard", "ctrl+`"),
         ("Format", "edit", format_), ("Search", "eye", "mod+shift+f"), ("Commands", "list", "mod+shift+p")],
        # The meeting app has to be in front. Teams, then Google Meet, then Zoom.
        [("Teams mic", "stop", "mod+shift+m"), ("Teams camera", "eye", "mod+shift+o"),
         ("Teams leave", "lock", "mod+shift+h"), ("Meet mic", "stop", "mod+d"), ("Meet camera", "eye", "mod+e"),
         ("Zoom mic", "stop", "cmd+shift+a" if OS_NAME == "mac" else "alt+a")],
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


APP_PAGE = [("Teams", "chat", "teams"), ("Outlook", "mail", "outlook"), ("Calculator", "calc", "calculator"),
            ("Browser", "web", "browser"), ("Files", "folder", "files"), ("VS Code", "code", "vscode")]

# What to try, in order, to open the apps known by name. On a Mac a plain name means `open -a`.
APPS = {
    "mac": {"teams": ["Microsoft Teams"], "outlook": ["Microsoft Outlook", "Mail"],
            "calculator": ["Calculator"], "browser": ["https://www.google.com"], "files": ["Finder"],
            "vscode": ["Visual Studio Code"]},
    "windows": {"teams": ["msteams:"], "outlook": ["outlook.exe", "olk.exe", "mailto:"],
                "calculator": ["calc.exe"], "browser": ["https://www.google.com"], "files": ["explorer.exe"],
                "vscode": ["vscode:"]},
    "linux": {"teams": ["teams-for-linux", "teams", "https://teams.microsoft.com"],
              "outlook": ["thunderbird", "evolution", "https://outlook.office.com"],
              "calculator": ["gnome-calculator", "kcalc", "galculator"],
              "browser": ["https://www.google.com"], "files": ["nautilus", "dolphin", "thunar"],
              "vscode": ["code"]},
}


def is_address(target):
    return bool(re.match(r"[a-z][a-z0-9+.-]+:", target, re.I))  # not a drive letter like C:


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
                subprocess.Popen([program] if program else ["xdg-open", os.path.expanduser(target)],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
            return ""
        except (OSError, subprocess.TimeoutExpired) as error:
            print("open:", target, "-", error)
    return f"Could not open {name} on {HOST}"[:120]


def upgraded(entries):
    """Entries that are still exactly what an older version wrote get what it should have written; anything you
    changed stays as it is."""
    out = []
    for entry in entries:
        for old, extra in OLD_STARTERS:
            if entry == old:
                entry = {**entry, **extra}
        out.append(entry)
    return out


def load_actions():
    """Read ~/.owly/actions.json, writing a starter file the first time."""
    try:
        if not ACTIONS_FILE.exists():
            ACTIONS_FILE.parent.mkdir(parents=True, exist_ok=True)
            ACTIONS_FILE.write_text(json.dumps(starter_actions(), indent=2) + "\n")
        entries = json.loads(ACTIONS_FILE.read_text())
        entries = upgraded(entries)
        return [e for e in entries if e.get("label") and (
            isinstance(e.get("run"), (list, str)) or isinstance(e.get("keys"), (list, str))
            or isinstance(e.get("type"), str) or isinstance(e.get("open"), str))][:MAX_ACTIONS]
    except (OSError, ValueError, AttributeError) as error:
        print("actions.json:", error)
        return []


MAC_CODES = {"enter": 36, "esc": 53, "tab": 48, "space": 49, "backspace": 51, "delete": 117,
             "up": 126, "down": 125, "left": 123, "right": 124, "print": 105}
MAC_CODES.update(zip((f"f{n}" for n in range(1, 13)), (122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111)))
MAC_CODES.update(zip("1234567890", (18, 19, 20, 21, 23, 22, 26, 28, 25, 29)))
# Punctuation by key, not as typed text: macOS ignores a typed ` or / while Control or Command is held.
MAC_CODES.update({"`": 50, "-": 27, "=": 24, "[": 33, "]": 30, ";": 41, "'": 39, ",": 43, ".": 47, "/": 44, "\\": 42})
MAC_HELD = {"cmd": "command down", "shift": "shift down", "ctrl": "control down", "alt": "option down"}
X_NAMES = {"enter": "Return", "esc": "Escape", "tab": "Tab", "space": "space", "backspace": "BackSpace",
           "delete": "Delete", "up": "Up", "down": "Down", "left": "Left", "right": "Right",
           "print": "Print", "cmd": "super", "win": "super", "`": "grave", "-": "minus", "=": "equal",
           "[": "bracketleft", "]": "bracketright", ";": "semicolon", "'": "apostrophe", ",": "comma",
           ".": "period", "/": "slash", "\\": "backslash"}
X_NAMES.update({f"f{n}": f"F{n}" for n in range(1, 13)})
WIN_CODES = {"enter": 0x0D, "esc": 0x1B, "tab": 0x09, "space": 0x20, "backspace": 0x08, "delete": 0x2E,
             "up": 0x26, "down": 0x28, "left": 0x25, "right": 0x27, "print": 0x2C, "shift": 0x10,
             "ctrl": 0x11, "alt": 0x12, "cmd": 0x5B, "win": 0x5B}
WIN_CODES.update({f"f{n}": 0x6F + n for n in range(1, 13)})


def keys_of(spec):
    parts = [p.strip().lower() for p in str(spec).split("+") if p.strip()]
    return [("cmd" if OS_NAME == "mac" else "ctrl") if p == "mod" else p for p in parts]


def checked(command):
    done = subprocess.run(command, capture_output=True, text=True, timeout=10)
    if done.returncode != 0:
        raise OSError((done.stderr or "failed").strip()[:120])


# Wayland desktops (Ubuntu's default) refuse xdotool: ydotool types there, through its own daemon.
EVDEV = {"ctrl": 29, "shift": 42, "alt": 56, "cmd": 125, "win": 125, "enter": 28, "esc": 1, "tab": 15,
         "space": 57, "backspace": 14, "delete": 111, "up": 103, "down": 108, "left": 105, "right": 106,
         "print": 99, "`": 41, "-": 12, "=": 13, "[": 26, "]": 27, ";": 39, "'": 40, "\\": 43, ",": 51, ".": 52, "/": 53}
EVDEV.update({letter: code for row, first in (("qwertyuiop", 16), ("asdfghjkl", 30), ("zxcvbnm", 44))
              for code, letter in enumerate(row, first)})
EVDEV.update({f"f{n}": code for n, code in enumerate((59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 87, 88), 1)})


def linux_tool():
    wayland = bool(os.environ.get("WAYLAND_DISPLAY"))
    for tool in (("ydotool", "xdotool") if wayland else ("xdotool", "ydotool")):
        if shutil.which(tool):
            return tool
    raise OSError("install ydotool" if wayland else "install xdotool")


def press(spec):
    """Press one shortcut in whatever app is in front."""
    *held, key = keys_of(spec)
    if OS_NAME == "mac":
        using = ", ".join(MAC_HELD[m] for m in held if m in MAC_HELD)
        what = f"key code {MAC_CODES[key]}" if key in MAC_CODES else f"keystroke {json.dumps(key[0])}"
        checked(["osascript", "-e", f'tell application "System Events" to {what}'
                 + (f" using {{{using}}}" if using else "")])
    elif OS_NAME == "linux":
        if linux_tool() == "ydotool":
            codes = [EVDEV[k] for k in held + [key]]
            checked(["ydotool", "key", *[f"{c}:1" for c in codes], *[f"{c}:0" for c in reversed(codes)]])
        else:
            checked(["xdotool", "key", "--clearmodifiers", "+".join(X_NAMES.get(k, k) for k in held + [key])])
    else:
        import ctypes
        user32 = ctypes.windll.user32
        codes = [WIN_CODES.get(k) or user32.VkKeyScanW(ord(k[0])) & 0xFF for k in held + [key]]
        for code in codes:
            user32.keybd_event(code, 0, 0, 0)
        for code in reversed(codes):
            user32.keybd_event(code, 0, 2, 0)


def type_text(text):
    if OS_NAME == "mac":
        checked(["osascript", "-e", f'tell application "System Events" to keystroke {json.dumps(text)}'])
    elif OS_NAME == "linux":
        if linux_tool() == "ydotool":
            checked(["ydotool", "type", "--", text])
        else:
            checked(["xdotool", "type", "--clearmodifiers", "--", text])
    else:
        import ctypes
        for letter in text:
            for up in (0, 2):
                ctypes.windll.user32.keybd_event(0, ord(letter), 4 | up, 0)  # 4: unicode
    press("enter")


def keys_allowed():
    """Whether macOS lets this process press keys. Asking through here never shows a prompt."""
    if OS_NAME != "mac":
        return True
    try:
        import ctypes
        services = ctypes.CDLL("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices")
        services.AXIsProcessTrusted.restype = ctypes.c_bool
        return bool(services.AXIsProcessTrusted())
    except (OSError, AttributeError):
        return True  # cannot tell: try, and report what happens


def responsible_app():
    """The app macOS holds responsible for us (Terminal, Visual Studio Code...), which is the one
    to switch on in the Accessibility list."""
    pid, found = os.getpid(), "the program running the bridge"
    for _ in range(12):
        line = output(["ps", "-o", "ppid=,comm=", "-p", str(pid)])
        if not line:
            break
        parent, _, command = line.strip().partition(" ")
        app = re.search(r"/([^/]+)\.app/", command)
        if app and app.group(1) != "Python":
            found = app.group(1)
        if not parent.isdigit() or int(parent) <= 1:
            break
        pid = int(parent)
    return found


def keys_help():
    return f"Mac Settings > Privacy & Security > Accessibility: press +, add {responsible_app()}, restart the bridge"


def in_front(action):
    """The action as it applies to the app in front: the first "when" rule that matches replaces the keys or text."""
    for rule in action.get("when") or []:
        try:
            if isinstance(rule, dict) and re.search(str(rule.get("app", "")), foreground_app() or "", re.I):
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
        done = subprocess.run(command, shell=isinstance(command, str), capture_output=True, text=True, errors="replace",
                              timeout=action.get("timeout", 180),
                              cwd=os.path.expanduser(action.get("cwd", "~")))
        text = (done.stdout or done.stderr).strip()
        return text[-160:] if text else ("Done" if done.returncode == 0 else f"Failed ({done.returncode})")
    except (OSError, subprocess.TimeoutExpired) as error:
        return f"Did not finish: {error}"[:160]


# ---------------------------------------------------------------- what is playing here
def output(command, timeout=3):
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
        return done.stdout.strip() if done.returncode == 0 else ""
    except (OSError, subprocess.TimeoutExpired):
        return ""


# Browsers that can be asked for their tabs, and what each calls a tab's title.
MAC_BROWSERS = (("Google Chrome", "title"), ("Brave Browser", "title"), ("Microsoft Edge", "title"),
                ("Arc", "title"), ("Safari", "name"))


def mac_browser_track():
    """A YouTube Music (or YouTube) tab, without installing anything. Only tabs on those two
    sites are looked at, and only the title is kept. No artist or progress this way."""
    audible = "Playing audio" in output(["pmset", "-g", "assertions"])
    for app, title in MAC_BROWSERS:
        if not output(["pgrep", "-x", app]):
            continue
        for site, name in (("music.youtube.com", "YouTube Music"), ("youtube.com/watch", "YouTube")):
            if name == "YouTube" and not audible:
                continue  # an open video that is quiet is not "now playing"
            found = output(["osascript", "-e", f"""tell application "{app}"
                repeat with w in windows
                    repeat with t in tabs of w
                        if URL of t contains "{site}" then return {title} of t
                    end repeat
                end repeat
            end tell
            return """""], timeout=20)  # the first time, macOS asks you to allow this
            found = re.sub(r"^\(\d+\)\s*", "", found)
            suffix = " - " + name
            if found.endswith(suffix):
                return {"title": found[: -len(suffix)], "artist": "", "app": name, "playing": audible,
                        "dur": 0, "pos": 0}
    return None


def now_playing_mac():
    # media-control (optional, `brew install media-control`) also sees browsers.
    if shutil.which("media-control"):
        try:
            info = json.loads(output(["media-control", "get", "--now"]) or "null")
        except ValueError:
            info = None
        if info and info.get("title"):
            bundle = str(info.get("bundleIdentifier", ""))
            track = {"title": info["title"], "artist": info.get("artist", ""), "app": bundle.split(".")[-1],
                     "playing": bool(info.get("playing")), "dur": info.get("duration") or 0,
                     "pos": info.get("elapsedTimeNow") or info.get("elapsedTime") or 0}
            if "repeatMode" in info:  # 1 off, 2 one, 3 all; shuffle: 1 off, 2 albums, 3 tracks
                track["rep"] = {2: 1, 3: 2}.get(info["repeatMode"], 0)
            if "shuffleMode" in info:
                track["shuf"] = int(info["shuffleMode"] > 1)
            return track
    paused = None
    for app, divisor, modes in (("Spotify", 1000, "shuffling & tab & repeating"),
                                ("Music", 1, "shuffle enabled & tab & song repeat")):
        if not output(["pgrep", "-x", app]):
            continue
        parts = output(["osascript", "-e", f"""tell application "{app}"
            set t to current track
            return (player state as string) & tab & (name of t) & tab & (artist of t) & tab & (duration of t) & tab & player position & tab & {modes}
        end tell"""]).split("\t")
        if len(parts) == 7:
            state, title, artist, length, position, shuffle, repeat = parts
            track = {"title": title, "artist": artist, "app": app, "playing": state == "playing",
                     "dur": float(length.replace(",", ".")) / divisor, "pos": float(position.replace(",", ".")),
                     "shuf": int(shuffle == "true"), "rep": {"one": 1, "all": 2, "true": 2}.get(repeat, 0)}
            if track["playing"]:
                return track
            paused = track
    web = mac_browser_track()
    if web and (web["playing"] or not paused):
        return web
    return paused


def now_playing_linux():
    if not shutil.which("playerctl"):
        return None
    form = "{{status}}\t{{title}}\t{{artist}}\t{{mpris:length}}\t{{position}}\t{{playerName}}"
    parts = output(["playerctl", "metadata", "--format", form]).split("\t")
    if len(parts) != 6 or not parts[1]:
        return None
    track = {"title": parts[1], "artist": parts[2], "app": parts[5], "playing": parts[0] == "Playing",
             "dur": int(parts[3] or 0) / 1e6, "pos": int(parts[4] or 0) / 1e6}
    loop, shuffle = output(["playerctl", "loop"]), output(["playerctl", "shuffle"])  # players that cannot say, are skipped
    if loop:
        track["rep"] = {"Track": 1, "Playlist": 2}.get(loop, 0)
    if shuffle:
        track["shuf"] = int(shuffle == "On")
    return track


async def now_playing_windows():
    try:  # optional: pip install winsdk
        from winsdk.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
    except ImportError:
        return None
    try:
        session = (await Manager.request_async()).get_current_session()
        if not session:
            return None
        props = await session.try_get_media_properties_async()
        timeline = session.get_timeline_properties()
        info = session.get_playback_info()
        track = {"title": props.title, "artist": props.artist,
                 "app": session.source_app_user_model_id.split("!")[-1].split(".")[0],
                 "playing": int(info.playback_status) == 4,
                 "dur": timeline.end_time.total_seconds(), "pos": timeline.position.total_seconds()}
        if info.auto_repeat_mode is not None:  # 0 none, 1 track, 2 list
            track["rep"] = int(info.auto_repeat_mode.value)
        if info.is_shuffle_active is not None:
            track["shuf"] = int(bool(info.is_shuffle_active.value))
        return track
    except OSError:
        return None


async def now_playing():
    if OS_NAME == "windows":
        return await now_playing_windows()
    return await asyncio.to_thread(now_playing_mac if OS_NAME == "mac" else now_playing_linux)


REPEAT_ORDER = {0: 2, 2: 1, 1: 0}  # off, all, one, off: the order players use


def mode_command(what, track):
    """The command that advances shuffle or repeat on the player in use, or None where nothing can."""
    rep, shuf = track.get("rep") or 0, track.get("shuf") or 0
    after = REPEAT_ORDER.get(rep, 0)
    if OS_NAME == "mac":
        if shutil.which("media-control"):
            if what == "repeat":
                return ["media-control", "repeat", ("off", "track", "playlist")[after]]
            return ["media-control", "shuffle", "off" if shuf else "tracks"]
        app = track.get("app")
        if app == "Music":
            script = f"set song repeat to {('off', 'one', 'all')[after]}" if what == "repeat" \
                else f"set shuffle enabled to {'false' if shuf else 'true'}"
        elif app == "Spotify":  # it can only repeat everything
            script = f"set repeating to {'false' if rep else 'true'}" if what == "repeat" \
                else f"set shuffling to {'false' if shuf else 'true'}"
        else:
            return None
        return ["osascript", "-e", f'tell application "{app}" to {script}']
    if OS_NAME == "linux" and shutil.which("playerctl"):
        if what == "repeat":
            return ["playerctl", "loop", ("None", "Track", "Playlist")[after]]
        return ["playerctl", "shuffle", "Off" if shuf else "On"]
    return None


def run_ok(command, timeout=6):
    """(worked, what it said when it did not): a player that is asked and does nothing should be heard."""
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    except (OSError, subprocess.TimeoutExpired) as error:
        return False, str(error)[:60]
    return done.returncode == 0, (done.stderr or done.stdout).strip().splitlines()[-1][:60] if done.returncode else ""


async def advance(what):
    """Step shuffle or repeat on to its next setting, as the device's button asks. "" when done,
    else the reason it was not."""
    if what not in ("shuffle", "repeat"):
        return "Unknown"
    track = await now_playing()
    if not track:
        return "Nothing is playing"
    if OS_NAME == "windows":
        try:  # optional: pip install winsdk
            from winsdk.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
            session = (await Manager.request_async()).get_current_session()
            if not session:
                return "No player"
            if what == "repeat":
                await session.try_change_auto_repeat_mode_async(REPEAT_ORDER.get(track.get("rep") or 0, 0))  # same numbers
            else:
                await session.try_change_shuffle_active_async(not track.get("shuf"))
            return ""
        except ImportError:
            return "Needs: pip install winsdk"
        except OSError as error:
            return str(error)[:60]
    command = await asyncio.to_thread(mode_command, what, track)
    if not command:
        return "This player cannot"
    ok, why = await asyncio.to_thread(run_ok, command)
    return "" if ok else (why or "The player refused")


def seek_command(seconds):
    """The command that moves the player to this second, or None where nothing can."""
    if OS_NAME == "mac":
        if shutil.which("media-control"):
            return ["media-control", "seek", str(seconds)]
        for app in ("Spotify", "Music"):  # the two players that can be told, whichever is open
            if output(["pgrep", "-x", app]):
                return ["osascript", "-e", f'tell application "{app}" to set player position to {seconds}']
    elif OS_NAME == "linux" and shutil.which("playerctl"):
        return ["playerctl", "position", str(seconds)]
    return None


async def seek(seconds):
    """Jump to a second of what is playing. The device only says where; how is decided here."""
    if not isinstance(seconds, (int, float)) or not 0 <= seconds < 86400:
        return
    seconds = round(float(seconds), 1)
    if OS_NAME == "windows":
        try:  # optional: pip install winsdk
            from winsdk.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
            session = (await Manager.request_async()).get_current_session()
            if session:
                await session.try_change_playback_position_async(int(seconds * 10_000_000))  # 100 ns steps
        except (ImportError, OSError):
            pass
        return
    command = await asyncio.to_thread(seek_command, seconds)
    if command:
        await asyncio.to_thread(output, command)

# Approving from a tiny screen is only safe if you can read the whole request there.
REMOTE_TOOLS = {"Bash", "PowerShell", "Read", "Glob", "Grep", "WebFetch", "WebSearch"}
MAX_HINT = 120


# ---------------------------------------------------------------- talking to the daemon
def to_daemon(message, wait=0.0):
    """Send one message to the local daemon. Returns its reply, or None. Never raises."""
    try:
        with socket.create_connection(("127.0.0.1", PORT), timeout=0.5) as s:
            s.sendall((json.dumps(message) + "\n").encode())
            s.settimeout(wait + 2)
            reply = s.makefile().readline()
        return json.loads(reply) if reply else None
    except (OSError, ValueError):
        return None


def daemon_up():
    """Is the bridge listening on this computer?"""
    try:
        socket.create_connection(("127.0.0.1", PORT), timeout=0.3).close()
        return True
    except OSError:
        return False


APP_LIMIT = 24 * 1024  # what Owly takes for one app


def web_call(host, pin, path, query, body=None):
    """One call to the web page Owly serves. Returns the reply, or raises ValueError."""
    address = f"http://{host}/api/{path}?{urllib.parse.urlencode(query)}"
    request = urllib.request.Request(address, data=body, headers={"X-Pin": pin, "Content-Type": "text/plain"})
    try:
        with urllib.request.urlopen(request, timeout=10) as reply:
            return reply.read().decode("utf-8", "replace")
    except urllib.error.HTTPError as error:
        said = error.read().decode("utf-8", "replace")
        raise ValueError("Wrong PIN" if error.code in (401, 403) else said or f"Error {error.code}") from None
    except OSError as error:
        raise ValueError(f"Cannot reach {host}: {getattr(error, 'reason', error)}") from None


def send_app(name, text, host="", pin=""):
    """Put an app on Owly and run it, over Wi-Fi if a host is given. "" or what went wrong."""
    if not host:
        reply = to_daemon({"cmd": "app", "name": name, "text": text}, wait=12)
        return "The bridge is not running: owly.py run" if reply is None else reply.get("error") or ""
    query = {"name": name, "app": 1}
    try:
        said = web_call(host, pin, "script", query, text.encode("utf-8"))
        if said != "ok":
            return said  # saved, but it has a mistake
        web_call(host, pin, "run", query, b"")
    except ValueError as error:
        return str(error)
    return ""


def web_pin(args):
    """The PIN Owly shows on its Wi-Fi screen. Asked for, so it stays out of your shell history."""
    if not args.host:
        return ""
    return args.pin or os.environ.get("OWLY_PIN") or getpass.getpass("PIN shown on Owly: ")


def run_add(args):
    """Add an app someone else wrote: show it first, send it only if you agree."""
    source = args.source
    try:
        if source.startswith("https://"):
            with urllib.request.urlopen(source, timeout=15) as reply:
                data = reply.read(APP_LIMIT + 1)
        elif "://" in source:
            sys.exit("Only https:// addresses or files on this computer")
        else:
            data = Path(source).read_bytes()[:APP_LIMIT + 1]
        text = data.decode("utf-8")
    except (OSError, ValueError) as error:
        sys.exit(f"Could not read it: {error}")
    name = urllib.parse.unquote(source.split("?")[0].rstrip("/").rsplit("/", 1)[-1])
    if not re.fullmatch(r"[\w][\w \-]{0,40}\.lua", name):
        sys.exit("The file name must be letters and numbers, ending in .lua")
    if len(data) > APP_LIMIT:
        sys.exit("Too long: apps are limited to 24 KB")
    print("".join(c for c in text if c.isprintable() or c in "\n\t"))  # no terminal tricks
    uses = sorted({w for w in re.findall(r"\b(action|clipboard|get|post|write|media)\b", text)})
    print(f"---\n{name}" + (f" mentions: {', '.join(uses)}. These reach outside the app." if uses else ""))
    if input("An app can do what Owly can do. Add it? [y/N] ").strip().lower() != "y":
        sys.exit("Not added")
    problem = send_app(name, text, args.host, web_pin(args))
    if problem:
        sys.exit(problem)
    print(f"{name} is on Owly")


def run_watch(args):
    """Run an app on Owly, and again each time the file is saved."""
    path = Path(args.file)
    if path.suffix != ".lua":
        sys.exit("The file name must end in .lua")
    if not args.once:
        print(f"Save {path.name} and Owly runs it. Ctrl-C stops watching.")
    seen, pin = None, web_pin(args)
    try:
        while True:
            try:
                stamp = path.stat().st_mtime_ns
                text = path.read_text(encoding="utf-8") if stamp != seen else None
            except (OSError, ValueError) as error:  # an editor replacing the file as it saves
                if args.once:
                    sys.exit(str(error))
                time.sleep(0.3)
                continue
            if text is not None:
                seen = stamp
                problem = send_app(path.name, text, args.host, pin)
                print(time.strftime("%H:%M:%S"), problem or "running on Owly", flush=True)
                if args.once:
                    sys.exit(1 if problem else 0)
            time.sleep(0.3)
    except KeyboardInterrupt:
        pass


def claude_accounts(extra=()):
    """Every Claude folder on this computer with a signed-in account: [(folder, email)].

    Looks at ~/.claude, ~/.claude-*, CLAUDE_CONFIG_DIR, OWLY_CLAUDE_DIRS (a list of folders) and
    folders a hook has reported. Only the account's email address is read; never its tokens."""
    home = Path.home()
    places = [(home / ".claude", home / ".claude.json")]  # the default keeps its file beside it
    others = [os.environ.get("CLAUDE_CONFIG_DIR"), *extra,
              *os.environ.get("OWLY_CLAUDE_DIRS", "").split(os.pathsep),
              *sorted(home.glob(".claude-*")), *sorted(home.glob(".claude_*"))]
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


def agent_message(agent, account, sid, state, msg=None):
    m = {"cmd": "agent", "agent": agent, "acct": account, "host": HOST, "sid": sid, "state": state}
    if msg is not None:
        m["msg"] = msg[:60]
    return m


# ---------------------------------------------------------------- hooks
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


def one_line(text, limit):
    """Text for a small screen: no Markdown marks, no line breaks."""
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", str(text or ""))  # links keep their words
    text = re.sub(r"[`*#>]+|^\s*[-+] ", " ", text, flags=re.M)
    return " ".join(text.split())[:limit]


def todo_progress(todos):
    """How far down its own to-do list the agent is, or None."""
    if not isinstance(todos, list):
        return None
    items = [t for t in todos if isinstance(t, dict)]
    if not items:
        return None
    now = next((t for t in items if t.get("status") == "in_progress"), {})
    return {"done": sum(t.get("status") == "completed" for t in items), "of": len(items),
            "now": one_line(now.get("activeForm") or now.get("content"), 48)}


# ---------------------------------------------------------------- the session's transcript
def model_name(model):
    """"claude-sonnet-5-5" -> "Sonnet 5.5"."""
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
            total = sum(used.get(k) or 0 for k in
                        ("input_tokens", "cache_read_input_tokens", "cache_creation_input_tokens"))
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
            if record.get("type") == "user" and not record.get("toolUseResult"):
                if isinstance(record["message"]["content"], str):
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
                    tokens = sum(used.get(k) or 0 for k in
                                 ("input_tokens", "output_tokens", "cache_creation_input_tokens"))
                    messages[message["id"]] = (at, tokens)  # one reply is logged several times
                except (ValueError, KeyError, TypeError, AttributeError):
                    continue
            self.files[path] = (offset + whole, messages)
            for key, (at, tokens) in messages.items():
                if at >= since and key not in counted:
                    counted.add(key)
                    total += tokens
        return total


# ---------------------------------------------------------------- questions
def question_for_device(tool_input):
    """(question, [labels]) if Claude's question fits on the device whole, else None: one
    question, pick one, two to four short answers."""
    try:
        questions = tool_input["questions"]
        if len(questions) != 1 or questions[0].get("multiSelect"):
            return None
        text = str(questions[0]["question"])
        labels = [str(option["label"]) for option in questions[0]["options"]]
    except (KeyError, TypeError, AttributeError):
        return None
    if not 2 <= len(labels) <= 4 or len(text) > 140 or any(len(label) > 34 for label in labels):
        return None
    return text, labels


def answered(tool_input, question, label):
    """What a PreToolUse hook prints to answer the question for you."""
    return {"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "allow",
                                   "updatedInput": {**tool_input, "answers": {question: label}}}}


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
            return any(isinstance(p, dict) and p.get("type") == "text"
                       and str(p.get("text", "")).startswith(INTERRUPTED) for p in parts)
        except (ValueError, KeyError, TypeError, AttributeError):
            continue
    return False


# ---------------------------------------------------------------- control from the device
def hook_output(event, reply):
    """What a hook prints so that Claude Code does what was asked on the device, or None."""
    if reply.get("halt") and event in ("PreToolUse", "PostToolUse"):
        out = {"continue": False, "stopReason": "Stopped from Owly"}
        if event == "PreToolUse":  # ending the turn alone would still let this call run
            out["hookSpecificOutput"] = {"hookEventName": event, "permissionDecision": "deny",
                                         "permissionDecisionReason": "Stopped from Owly"}
        return out
    if reply.get("say"):
        words = f"Message from the user, sent from their Owly device: {reply['say']}"
        if event == "PostToolUse":
            return {"hookSpecificOutput": {"hookEventName": event, "additionalContext": words}}
        if event == "Stop":  # it was about to finish: carry on with this instead
            return {"decision": "block", "reason": words}
    return None


def read_stdin():
    """Claude Code sends UTF-8. Windows would otherwise read it as its local code page and fail."""
    stream = getattr(sys.stdin, "buffer", None)
    return stream.read().decode("utf-8", "replace") if stream else sys.stdin.read()


def request_key(data):
    raw = json.dumps([data.get("tool_name"), data.get("tool_input")], sort_keys=True)
    return hashlib.sha1(raw.encode()).hexdigest()[:12]


def readable_hint(tool, tool_input):
    """The full request as short printable text, or None if it cannot be shown completely."""
    if tool not in REMOTE_TOOLS:
        return None
    for field in ("command", "file_path", "url", "query", "pattern"):
        if field in tool_input:
            text = str(tool_input[field])
            if field == "pattern" and tool_input.get("path"):
                text += " in " + str(tool_input["path"])
            break
    else:
        return None
    if len(text) > MAX_HINT or not text.isascii() or any(c < " " for c in text):
        return None
    return text


class Hook:
    """One event from an agent, and how to tell the daemon about it."""

    def __init__(self, data, args):
        self.data = data
        self.event = data.get("hook_event_name", "")
        self.agent = args.agent
        self.claude = args.agent == "claude"
        self.wait = args.wait
        self.account = account_label(args.agent, args.account)
        self.sid = str(data.get("session_id", "default"))[:12]
        # The folder the session was opened in: the agent may since have moved into a subfolder.
        self.folder = str((self.claude and os.environ.get("CLAUDE_PROJECT_DIR")) or data.get("cwd") or "")
        self.project = os.path.basename(self.folder.rstrip("/\\")) or args.agent
        self.tool = str(data.get("tool_name", "?"))
        self.tool_input = data.get("tool_input") or {}

    def report(self, state, msg=None, **extra):
        """How the session is now. What is None is left out."""
        message = agent_message(self.agent, self.account, self.sid, state, self.project if msg is None else msg)
        message.update({k: v for k, v in extra.items() if v is not None})
        if self.folder:
            message["cwd"] = self.folder  # stays on this computer: the daemon keeps it
            message["proj"] = self.project[:24]
        if self.claude:
            self.add_claude(message)
        # These three are where Claude Code can be told to stop or be handed a message.
        if self.claude and self.event in ("PreToolUse", "PostToolUse", "Stop"):
            output = hook_output(self.event, to_daemon({**message, "want": True}, wait=1) or {})
            if output:
                print(json.dumps(output))
        else:
            to_daemon(message)

    def add_claude(self, message):
        transcript = self.data.get("transcript_path")
        if transcript:
            message["tp"] = str(transcript)  # stays on this computer too
        if os.environ.get("CLAUDE_CONFIG_DIR"):
            message["folder"] = os.environ["CLAUDE_CONFIG_DIR"]  # so the daemon finds the account
        if self.event in ("PostToolUse", "Stop", "SessionStart"):
            message.update(context_of(transcript))

    def ask(self, tool, hint, **more):
        """Put a question on the device and wait for the tap. {} if nobody answered."""
        return to_daemon({"cmd": "ask", "id": uuid.uuid4().hex[:12], "agent": self.agent, "acct": self.account,
                          "host": HOST, "sid": self.sid, "key": request_key(self.data), "tool": tool, "hint": hint,
                          **more, "wait": self.wait}, wait=self.wait) or {}


def on_permission_request(hook):
    hint = readable_hint(hook.tool, hook.tool_input)
    hook.report("waiting", f"{hook.tool} in {hook.project}", made=["wait", one_line(hint or hook.tool, 60)])
    if hint is None or not hook.claude or hook.wait <= 0:
        return  # you decide at the computer
    decision = hook.ask(hook.tool, hint).get("decision")
    if decision in ("once", "deny"):
        result = {"behavior": "allow"} if decision == "once" else {"behavior": "deny", "message": "Denied on Owly"}
        print(json.dumps({"hookSpecificOutput": {"hookEventName": "PermissionRequest", "decision": result}}))


def on_session_start(hook):
    model = hook.data.get("model")
    hook.report("idle", model=model_name(model) if model else None)


def on_stop_failure(hook):
    error = hook.data.get("error")
    if error == "rate_limit":
        hook.report("limit", event=hook.event, reply="You have hit a usage limit.")
    else:
        hook.report("failed", event=hook.event, reply=one_line(f"Stopped: {error}", 80))


def on_task(hook):
    hook.report("running", event=hook.event, step={"id": str(hook.data.get("task_id", "")),
                                                   "name": one_line(hook.data.get("task_subject"), 48)})


def on_prompt(hook):
    asked = one_line(hook.data.get("prompt"), 140)
    hook.report("running", event=hook.event, doing="Thinking", task=asked, made=["ask", asked])


def on_tool(hook):
    """Says what is happening. Prints nothing unless you answered a question on Owly, so it decides nothing."""
    todo = todo_progress(hook.tool_input.get("todos")) if hook.tool == "TodoWrite" else None
    said = one_line(last_said(hook.data.get("transcript_path")), 200) if hook.claude else ""
    hook.report("running", event=hook.event, doing=activity(hook.tool, hook.tool_input), todo=todo or None,
                made=flow_step(hook.tool, hook.tool_input) or None, said=said or None)
    asked = question_for_device(hook.tool_input) if hook.tool == "AskUserQuestion" and hook.claude else None
    if not asked or hook.wait <= 0:
        return
    question, labels = asked
    hook.report("waiting", f"a question in {hook.project}")
    reply = hook.ask("Question", question, options=labels)
    choice = reply.get("choice")
    if reply.get("decision") == "option" and isinstance(choice, int) and 0 <= choice < len(labels):
        print(json.dumps(answered(hook.tool_input, question, labels[choice])))


def on_tool_done(hook):
    hook.report("running", event=hook.event, key=request_key(hook.data))


def on_tool_failed(hook):
    if hook.data.get("is_interrupt"):
        return on_interrupt(hook)
    hook.report("running", event=hook.event, doing=one_line(f"{hook.data.get('tool_name', 'A step')} failed", 48))


def on_interrupt(hook):
    hook.report("idle", "Interrupted", event=hook.event)


def on_notification(hook):
    if hook.data.get("notification_type") in ("permission_prompt", "elicitation_dialog"):
        hook.report("waiting", f"needs you: {hook.project}")


def on_stop(hook):
    full = str(hook.data.get("last_assistant_message") or "")[:20000]
    reply = one_line(full, 220)
    hook.report("done", event=hook.event, made=["done", reply[:200]], reply=reply or None, full=full if reply else None)


def on_helper(hook):
    hook.report("running", event=hook.event, doing=one_line("Helper: " + str(hook.data.get("agent_type") or "agent"), 48))


HOOKS = {
    "SessionStart": on_session_start,
    "UserPromptSubmit": on_prompt,
    "PreToolUse": on_tool,
    "PermissionRequest": on_permission_request,
    "PostToolUse": on_tool_done,
    "PostToolUseFailure": on_tool_failed,
    "TaskCreated": on_task,
    "TaskCompleted": on_task,
    "SubagentStart": on_helper,
    "SubagentStop": lambda hook: hook.report("running", event=hook.event, doing="Helper finished"),
    "PreCompact": lambda hook: hook.report("running", event=hook.event, doing="Making room"),
    "Notification": on_notification,
    "Interrupt": on_interrupt,
    "Stop": on_stop,
    "StopFailure": on_stop_failure,
    "SessionEnd": lambda hook: hook.report("gone", event=hook.event),
}


def run_hook(args):
    try:
        data = json.loads(read_stdin())
    except ValueError:
        return
    handle = HOOKS.get(data.get("hook_event_name", ""))
    if handle:
        handle(Hook(data, args))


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


# ---------------------------------------------------------------- Claude's own limits
# `claude -p /usage` is answered by Claude Code itself, without asking a model: it costs nothing
# and gives the figures /usage shows on screen. Owly never reads the sign-in.
MONTHS = "jan feb mar apr may jun jul aug sep oct nov dec".split()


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
        when = now.replace(hour=int(hour) % 12 + (12 if half == "pm" else 0), minute=int(minute or 0),
                           second=0, microsecond=0)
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
    env = {k: v for k, v in os.environ.items()
           if k not in ("CLAUDECODE", "CLAUDE_CODE_ENTRYPOINT", "CLAUDE_CODE_SSE_PORT", "CLAUDE_CONFIG_DIR")}
    if folder != Path.home() / ".claude":
        env["CLAUDE_CONFIG_DIR"] = str(folder)
    try:
        quiet.mkdir(exist_ok=True)
        settings = quiet / "usage-settings.json"  # so asking does not look like a session of yours
        settings.write_text('{"disableAllHooks": true}', encoding="utf-8")
        done = subprocess.run([program, "-p", "/usage", "--output-format", "json", "--settings",
                               str(settings), "--no-session-persistence"],
                              cwd=quiet, env=env, stdin=subprocess.DEVNULL, capture_output=True,
                              encoding="utf-8", errors="replace", timeout=60,
                              creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        answer = json.loads(done.stdout)
        if answer.get("num_turns") != 0:
            return None
        return parse_usage(str(answer.get("result", "")))
    except (OSError, ValueError, AttributeError, subprocess.TimeoutExpired):
        return {}


# ---------------------------------------------------------------- CodexBar (optional)
# If the CodexBar command line tool is installed (macOS: steipete/CodexBar, Windows:
# Win-CodexBar), it also reports limits while no agent is running.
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
            left = max(0, int(datetime.fromisoformat(reset.replace("Z", "+00:00")).timestamp()
                              - time.time()))
        except ValueError:
            pass
    return max(0, min(100, round(used))), left


def codexbar_message(text, provider, account):
    try:
        records = json.loads(text)
    except ValueError:
        return None
    for record in records if isinstance(records, list) else [records]:
        if not isinstance(record, dict) or record.get("error") or \
                str(record.get("provider", provider)).lower() != provider:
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
    how = ["-p", provider, "--json"] if platform.system() == "Windows" else \
          ["--provider", provider, "--format", "json"]
    try:
        done = subprocess.run([tool, "usage", *how], capture_output=True, text=True, timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        return None
    # It can exit with an error and still print a usable answer.
    return codexbar_message(done.stdout, provider, account_label(provider, None))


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
        subprocess.run(args.wrap, shell=True, input=raw, text=True, encoding="utf-8", errors="replace")
        return
    parts = [(data.get("model") or {}).get("display_name", ""),
             os.path.basename(str(data.get("cwd", "")).rstrip("/\\"))]
    if message:
        parts += [f"{label} {message[key]}%" for label, key in (("5h", "h5"), ("7d", "d7"))
                  if key in message]
    if not daemon_up():
        parts.append("Owly off")  # the hooks have nobody to tell: owly.py doctor says why
    print(" | ".join(p for p in parts if p))


def autostart_path():
    if OS_NAME == "mac":
        return Path.home() / "Library/LaunchAgents/local.owly.bridge.plist"
    if OS_NAME == "linux":
        return Path.home() / ".config/systemd/user/owly.service"
    return Path(os.environ.get("APPDATA", "")) / "Microsoft/Windows/Start Menu/Programs/Startup/owly.vbs"


def hook_report(folder):
    """What Owly has installed in one Claude folder: (events with a hook, events missing, programs that no longer exist)."""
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
                    if path.startswith(("/", "~")) or path[1:3] == ":\\" or path[1:3] == ":/":
                        if not Path(path).expanduser().exists() and path not in gone:
                            gone.append(path)
    return sorted(set(have)), [e for e in claude_events() if e not in have], gone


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
    check(importlib.util.find_spec("bleak") is not None, "Bluetooth library",
          "Run the install script again, or: " + sys.executable + " -m pip install bleak")
    check(daemon_up(), "The bridge is running",
          "Start it with: owly.py run   (and: owly.py autostart, to start it when you sign in)")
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
        check(bool(have) and not missing and not gone, f"Claude hooks in {name} ({len(have)} of {len(claude_events())})",
              "Run: owly.py install claude" + (f"   (missing: {', '.join(missing)})" if missing and have else "")
              + (f"   (not found: {', '.join(gone)})" if gone else ""))
    print("Everything works." if not bad else f"{len(bad)} to fix.")
    sys.exit(1 if bad else 0)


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
        to_daemon(agent_message(args.agent, account, sid, "done",
                                label if code == 0 else f"{label}: exit {code}"))
    sys.exit(code)


# ---------------------------------------------------------------- install into agents
CLAUDE_EVENTS = ["SessionStart", "UserPromptSubmit", "PreToolUse", "PermissionRequest", "PostToolUse",
                 "TaskCreated", "TaskCompleted", "Notification", "Stop", "StopFailure", "SessionEnd"]
# Helpers, a failed step and making room: added only when Claude Code is known to be recent enough, since
# an event it does not know may make it refuse the whole settings file.
CLAUDE_NEWER = ["SubagentStart", "SubagentStop", "PostToolUseFailure", "PreCompact"]
NEWER_FROM = (2, 1, 0)


def claude_version():
    """Claude Code's version as a tuple, or None if it is not on the PATH or says something else."""
    program = shutil.which("claude")
    for place in ("~/.claude/local/claude", "~/.local/bin/claude"):  # the installers' own places: often an alias, not on the PATH
        program = program or (str(Path(place).expanduser()) if Path(place).expanduser().exists() else None)
    try:
        said = subprocess.run([program, "--version"], capture_output=True, text=True, timeout=10).stdout if program else ""
    except (OSError, subprocess.SubprocessError):
        return None
    found = re.match(r"(\d+)\.(\d+)\.(\d+)", said.strip())
    return tuple(int(n) for n in found.groups()) if found else None


def claude_events():
    version = claude_version()
    return CLAUDE_EVENTS + (CLAUDE_NEWER if version and version >= NEWER_FROM else [])
CODEX_EVENTS = ["SessionStart", "UserPromptSubmit", "PermissionRequest", "PostToolUse", "Stop",
                "SessionEnd"]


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
        return install_into(args, Path(base).expanduser() / "hooks.json", CODEX_EVENTS)
    if args.config_dir or args.account:  # one named folder
        folders = [args.config_dir or os.environ.get("CLAUDE_CONFIG_DIR") or Path.home() / ".claude"]
    else:  # every account on this computer
        folders = [folder for folder, _ in claude_accounts()] or [Path.home() / ".claude"]
    for folder in folders:
        install_into(args, Path(folder).expanduser() / "settings.json", claude_events())


def install_into(args, path, events):
    script = Path(__file__).resolve()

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
                handler = {"type": "command", "command": sys.executable,
                           "args": [str(script), *extra]}
            else:
                handler = {"type": "command",
                           "command": shell_command(sys.executable, script, *extra)}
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
            settings["statusLine"] = {"type": "command",
                                      "command": shell_command(sys.executable, script, *extra)}
        else:
            print("You already have a status line, so usage limits are not wired up. To add them,")
            print("set statusLine.command to:")
            print(" ", shell_command(sys.executable, script, "statusline", "--wrap",
                                     current.get("command", "")))

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    print(("removed from " if args.uninstall else "installed into ") + str(path))
    if args.agent == "codex" and not args.uninstall:
        print("In Codex, run /hooks once and trust the new hooks.")


# ---------------------------------------------------------------- start at login
def run_autostart(args):
    script = str(Path(__file__).resolve())
    python = sys.executable
    if OS_NAME == "mac":
        path = Path.home() / "Library/LaunchAgents/local.owly.bridge.plist"
        log = Path.home() / "Library/Logs/owly.log"
        text = f"""<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>local.owly.bridge</string>
  <key>ProgramArguments</key><array>
    <string>{python}</string><string>-u</string><string>{script}</string><string>run</string>
  </array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>{log}</string>
  <key>StandardErrorPath</key><string>{log}</string>
</dict></plist>
"""
        on = [["launchctl", "load", "-w", str(path)]]
        off = [["launchctl", "unload", "-w", str(path)]]
    elif OS_NAME == "linux":
        path = Path.home() / ".config/systemd/user/owly.service"
        text = f"""[Unit]
Description=Owly bridge

[Service]
ExecStart="{python}" -u "{script}" run
Restart=always
RestartSec=5

[Install]
WantedBy=default.target
"""
        on = [["systemctl", "--user", "daemon-reload"],
              ["systemctl", "--user", "enable", "--now", "owly.service"]]
        off = [["systemctl", "--user", "disable", "--now", "owly.service"]]
    else:
        path = (Path(os.environ["APPDATA"])
                / "Microsoft/Windows/Start Menu/Programs/Startup/owly.vbs")
        windowless = Path(python).with_name("pythonw.exe")
        runner = windowless if windowless.exists() else Path(python)
        text = f'CreateObject("WScript.Shell").Run """{runner}"" ""{script}"" run", 0, False\n'
        on, off = [["wscript.exe", str(path)]], []

    if args.remove:
        for command in off:
            subprocess.call(command)
        path.unlink(missing_ok=True)
        print("removed", path)
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    for command in on:
        subprocess.call(command)
    print("will start at login:", path)


# ---------------------------------------------------------------- games (Play mode)
OBJECTS = ["wheel", "board", "paddle", "cue", "runner", "plane"]
GAME_WORDS = ("skate", "snowboard", "surf", "temple run", "dino", "tennis", "ping pong", "badminton", "cricket",
              "golf", "snooker", "pool", "billiard", "carrom", "racing", "asphalt", "kart", "forza", "moto",
              "need for speed", "flight", "plane")


def foreground_app():
    """Name of the program in front (window title on Windows and Linux), or ""."""
    try:
        if sys.platform == "darwin":
            front = subprocess.run(["lsappinfo", "front"], capture_output=True, text=True, timeout=3).stdout.strip()
            if not front or front.startswith("!!"):  # "!!none": nothing is in front, as when the screen is locked
                return ""
            out = subprocess.run(["lsappinfo", "info", "-only", "name", front],
                                 capture_output=True, text=True, timeout=3).stdout
            return out.split("=")[-1].strip().strip('"')
        if os.name == "nt":
            import ctypes
            user32 = ctypes.windll.user32
            title = ctypes.create_unicode_buffer(200)
            user32.GetWindowTextW(user32.GetForegroundWindow(), title, 200)
            return title.value
        return subprocess.run(["xdotool", "getactivewindow", "getwindowname"],
                              capture_output=True, text=True, timeout=3).stdout.strip()
    except (OSError, subprocess.SubprocessError, AttributeError):
        return ""


def run_game(args):
    """Tell Owly which game you are playing; --ai asks Claude once which control suits it."""
    message = {"cmd": "game", "name": args.name[:28]}
    if args.ai:
        question = ("Which one motion control fits the video game %r best? Answer with exactly one word from: %s."
                    % (args.name, ", ".join(OBJECTS)))
        try:
            answer = subprocess.run(["claude", "-p", question], capture_output=True, text=True,
                                    timeout=60).stdout.lower()
            found = [i for i, word in enumerate(OBJECTS) if word in answer]
            if len(found) == 1:
                message["object"] = found[0]
                print("Claude suggests:", OBJECTS[found[0]])
        except (OSError, subprocess.SubprocessError) as error:
            print("could not ask Claude:", error)
    to_daemon(message)


# ---------------------------------------------------------------- notes and tasks in a folder
# Owly's notes are Markdown files, and its to-do list is one too (To-do.md), so a folder inside
# an Obsidian vault, iCloud Drive or Dropbox carries them to your other devices.
SYNC_FILE = Path(os.environ.get("OWLY_SYNC", Path.home() / ".owly" / "sync.json"))
TASKS_NAME = "To-do.md"
TASK_BYTES, MAX_TASKS, NOTE_BYTES = 63, 30, 4000  # what the device holds
TASK_LINE = re.compile(r"^\s*[-*+] \[( |x|X)\] +(.*?)(?: *\(@(\d{4}-\d\d-\d\d)(?: (\d\d:\d\d))?\))?\s*$")


def sync_config():
    try:
        config = json.loads(SYNC_FILE.read_text(encoding="utf-8"))
        return config if isinstance(config, dict) else {}
    except (OSError, ValueError):
        return {}


def save_text(path, text):
    """Whole or not at all: a half-written note is worse than an old one."""
    path.parent.mkdir(parents=True, exist_ok=True)
    draft = path.with_name("." + path.name + ".tmp")
    draft.write_bytes(text.encode("utf-8"))
    os.replace(draft, path)


def text_hash(data):
    """FNV-1a, as the device computes it."""
    h = 2166136261
    for byte in data:
        h = ((h ^ byte) * 16777619) & 0xFFFFFFFF
    return h


def task_key(text):
    """A task as the device keeps it: one line of at most 63 bytes. Tasks are matched on this."""
    return " ".join(text.split()).encode("utf-8")[:TASK_BYTES].decode("utf-8", "ignore").strip()


def due_stamp(day, clock):
    """"2026-12-21", "09:00" -> the device's local seconds. It keeps wall time, not UTC."""
    try:
        return calendar.timegm(time.strptime(f"{day} {clock or '09:00'}", "%Y-%m-%d %H:%M"))
    except (ValueError, OverflowError):
        return 0


def task_line(text, done, due):
    when = time.strftime(" (@%Y-%m-%d %H:%M)", time.gmtime(due)) if due else ""
    return f"- [{'x' if done else ' '}] {text}{when}"


def read_tasks(markdown):
    """{key: [text, done, due]} for the check boxes in a Markdown file, in its order."""
    tasks = {}
    for line in markdown.splitlines():
        found = TASK_LINE.match(line)
        if found and task_key(found[2]) and task_key(found[2]) not in tasks:
            tasks[task_key(found[2])] = [found[2], int(found[1] != " "),
                                         due_stamp(found[3], found[4]) if found[3] else 0]
    return tasks


def merge_tasks(base, device, file):
    """What both sides should hold, given what they last agreed on (`base`, {key: [done, due]}).
    A task removed on either side is removed; otherwise the side that changed a thing wins."""
    merged = {}
    for key in [*file, *(k for k in device if k not in file)]:
        here, there, was = device.get(key), file.get(key), base.get(key)
        if was is not None and (here is None or there is None):
            continue  # it was on both, and one side has deleted it
        text = (there or here)[0]
        if here is None or there is None:
            merged[key] = [text, (here or there)[1], (here or there)[2]]
        elif was is None:
            merged[key] = [text, here[1] | there[1], here[2] or there[2]]
        else:
            merged[key] = [text, *(here[i] if here[i] != was[i - 1] else there[i] for i in (1, 2))]
    return merged


def write_tasks(markdown, tasks):
    """The file with its check boxes brought up to date; every other line stays as written."""
    lines, seen = [], set()
    for line in markdown.splitlines():
        found = TASK_LINE.match(line)
        key = task_key(found[2]) if found else ""
        if not key:  # not a task
            lines.append(line)
            continue
        if key in seen:  # a second copy stays for as long as the task does
            if key in tasks:
                lines.append(line)
            continue
        seen.add(key)
        if key in tasks:
            indent = line[:len(line) - len(line.lstrip())]
            old = (int(found[1] != " "), due_stamp(found[3], found[4]) if found[3] else 0)
            lines.append(line if old == tuple(tasks[key][1:]) else indent + task_line(*tasks[key]))
    new = [task_line(*task) for key, task in tasks.items() if key not in seen]
    if new:
        last = max((i for i, line in enumerate(lines) if TASK_LINE.match(line)), default=len(lines) - 1)
        lines[last + 1:last + 1] = new
    return "".join(line + "\n" for line in lines)


def folder_notes(folder):
    """{name: (hash or None, bytes)}. None: too big to carry, so left alone on both sides."""
    notes = {}
    for path in folder.glob("*.md"):
        if path.name == TASKS_NAME or path.name.startswith(".") or len(path.name.encode("utf-8")) > 64:
            continue
        try:
            data = path.read_bytes()
            data.decode("utf-8")
        except (OSError, UnicodeDecodeError):
            data = None
        small = data is not None and len(data) <= NOTE_BYTES
        notes[path.name] = (text_hash(data) if small else None, data)
    for path in folder.glob(".*.md.icloud"):  # iCloud took the copy off this disk: not a deletion
        notes[path.name[1:-7]] = (None, None)
    return notes


def to_trash(path):
    """Deleted on Owly: moved aside, never destroyed."""
    trash = path.parent / ".trash"
    trash.mkdir(exist_ok=True)
    target, n = trash / path.name, 1
    while target.exists():
        n += 1
        target = trash / f"{path.stem} {n}{path.suffix}"
    os.replace(path, target)


def folder_stamp(folder):
    """Changes when a Markdown file in the folder does."""
    try:
        return tuple(sorted((p.name, p.stat().st_mtime_ns, p.stat().st_size) for p in folder.glob("*.md")))
    except OSError:
        return ()


async def sync_tasks(ask, folder, state, seen, did):
    """The to-do list. A wiped device has a new id: then nothing counts as deleted, both sides are added up."""
    base = state.get("tasks", {}) if state.get("id") == seen.get("id") else {}
    path = folder / TASKS_NAME
    fresh = not path.exists()
    if fresh:
        base = {}
    markdown = "# To-do\n\n" if fresh else path.read_text(encoding="utf-8")
    device = {task_key(t[0]): [t[0], int(t[1]), int(t[2])] for t in seen.get("tasks", [])}
    file = read_tasks(markdown)
    merged = merge_tasks(base, device, file)
    carried = list(merged)
    if len(carried) > MAX_TASKS:  # the device is full: what is finished waits in the file
        carried = sorted(carried, key=lambda k: merged[k][1])[:MAX_TASKS]
    send = [[k, merged[k][1], merged[k][2]] for k in merged if k in carried]
    sent = True
    if sorted(send) != sorted([k, v[1], v[2]] for k, v in device.items()):
        answer = await ask({"cmd": "tasks_put", "list": send})
        sent = bool(answer and answer.get("ok"))
        did.append("tasks to Owly")
    updated = write_tasks(markdown, merged)
    if fresh or read_tasks(updated) != file:
        save_text(path, updated)
        did.append("tasks to the folder")
    if sent:
        state["tasks"] = {k: merged[k][1:] for k in carried}
        state["id"] = seen.get("id")


async def sync_note(ask, path, theirs, mine, was, did):
    """One note, by the hashes of the device's copy (`theirs`) and of the folder's, and the one agreed on last time (`was`).
    `mine` is (hash, bytes). A hash is None where there is no such note. Returns the hash agreed on now, or None."""
    name, (here, data) = path.name, mine

    async def put():
        answer = await ask({"cmd": "md_put", "name": name, "text": data.decode("utf-8")})
        if answer and answer.get("ok"):
            did.append(f"{name} to Owly")
            return True
        return False

    if theirs == here:
        return here
    if here is None and was is not None and theirs == was:  # deleted in the folder
        answer = await ask({"cmd": "md_del", "name": name})
        if not (answer and answer.get("ok")):
            return was
        did.append(f"{name} deleted on Owly")
        return None
    if theirs is None and was is not None and here == was:  # deleted on Owly
        to_trash(path)
        did.append(f"{name} moved to .trash")
        return None
    if theirs is None or (here is not None and theirs == was):  # new or changed in the folder
        return here if await put() else was
    # new or changed on Owly, or on both
    answer = await ask({"cmd": "md_get", "name": name})
    if not answer or "text" not in answer:
        return was
    text = answer["text"]
    if here is None or here == was:
        save_text(path, text)
        did.append(f"{name} to the folder")
        return text_hash(text.encode("utf-8"))
    copy = path.with_name(f"{path.stem[:40]} (Owly).md")  # changed on both: keep both, the folder's under the old name
    if not copy.exists():
        save_text(copy, text)
        did.append(f"{name} changed on both: kept {copy.name}")
    return here if await put() else None


async def sync_notes(ask, folder, agreed, seen, did):
    """Every note on either side. Returns what both now agree on: {name: hash}."""
    theirs, mine, now = dict(seen.get("notes", [])), folder_notes(folder), {}
    for name in sorted({*theirs, *mine, *agreed}):
        was = agreed.get(name)
        if theirs.get(name, "") is None or mine.get(name, ("",))[0] is None:
            settled = was  # there, but one side cannot read it: leave it be
        else:
            settled = await sync_note(ask, folder / name, theirs.get(name), mine.get(name, (None, None)), was, did)
        if settled is not None:
            now[name] = settled
    return now


async def sync_folder(ask, folder, state):
    """One round between the device (`ask(message)` -> its answer) and `folder`. `state` is what
    they agreed on last time, and is updated. Returns a line for each thing that was done, or None
    if the device did not answer."""
    seen = await ask({"cmd": "sync"})
    if not seen or seen.get("cmd") != "sync":
        return None
    did = []
    folder.mkdir(parents=True, exist_ok=True)
    # To-do.md is always written, so a folder without it is new, moved or emptied: then nothing
    # counts as deleted, and it is filled again.
    fresh = not (folder / TASKS_NAME).exists()
    await sync_tasks(ask, folder, state, seen, did)
    card = seen.get("card")
    if card:  # without a card there are no notes on the device: leave the folder's be
        agreed = state.get("notes", {}) if state.get("card") == card and not fresh else {}
        state["notes"] = await sync_notes(ask, folder, agreed, seen, did)
        state["card"] = card
    return did


def run_notes(args):
    config = sync_config()
    if args.off:
        config.pop("folder", None)
    elif args.folder:
        config["folder"] = str(Path(args.folder).expanduser().resolve())
    if args.off or args.folder:
        save_text(SYNC_FILE, json.dumps(config, indent=1))
    folder = config.get("folder")
    print(f"Notes and to-dos sync with {folder}" if folder else
          "Notes are not syncing. Choose a folder, for example one inside your Obsidian vault:\n"
          "  owly.py notes ~/Documents/MyVault/Owly")


# ---------------------------------------------------------------- which Owly is yours
# Each Owly ends its name with four characters of its own ("Owly 3A7F"), so that in a room with
# several, a computer keeps to the one that was chosen.
DEVICE_FILE = Path(os.environ.get("OWLY_DEVICE", Path.home() / ".owly" / "device.json"))


def owly_name(device, advert):
    name = advert.local_name or device.name or ""
    return name if name == "Owly" or name.startswith("Owly ") else ""


def owly_code(name):
    last = name.rsplit(" ", 1)[-1].upper()
    return last if len(last) == 4 and all(c in "0123456789ABCDEF" for c in last) else ""


def chosen_code():
    try:
        return str(json.loads(DEVICE_FILE.read_text(encoding="utf-8"))["code"]).upper()
    except (OSError, ValueError, KeyError, TypeError):
        return ""


def keep_code(code):
    if code:
        save_text(DEVICE_FILE, json.dumps({"code": code}))
    elif DEVICE_FILE.exists():
        DEVICE_FILE.unlink()


def pick_owly(names, code):
    """The name to connect to: the chosen Owly, or else the only one in range. None if unsure."""
    if code:
        names = [name for name in names if owly_code(name) == code]
    return names[0] if names and len({owly_code(name) for name in names}) == 1 else None


async def owlys_in_range(seconds=8):
    from bleak import BleakScanner

    found = await BleakScanner.discover(timeout=seconds, return_adv=True)
    pairs = ((owly_name(device, advert), device) for device, advert in found.values())
    return {name: device for name, device in pairs if name}


def run_device(args):
    """Say which Owly this computer talks to, or choose it."""
    if args.forget:
        keep_code("")
        print("Forgotten: the next Owly found on its own will be used.")
        return
    code = (args.code or "").upper()
    if not code:
        print("Looking for Owlys...")
        try:
            names = sorted(asyncio.run(owlys_in_range()))
        except Exception as error:  # no Bluetooth, or no permission to use it
            print("Could not look:", error)
            return
        print("In range:", ", ".join(names) if names else "none")
        codes = sorted({owly_code(name) for name in names} - {""})
        if len(codes) > 1 and sys.stdin.isatty():
            try:
                code = input("Type the four characters of yours (Settings > About on Owly): ").strip().upper()
            except EOFError:
                code = ""
        if not code:
            print(f"Yours: {chosen_code()}" if chosen_code() else "None chosen yet.")
            return
    if not owly_code("Owly " + code):
        print("That is not an Owly's code: it is four characters, 0-9 and A-F.")
        sys.exit(1)
    keep_code(code)
    print(f"This computer now keeps to Owly {code}.")


# ---------------------------------------------------------------- place and weather
# Owly has no GPS. You say where you are (or this computer works it out, if you let it), and the
# weather for that place comes from Open-Meteo, which needs no account or key. Only a place name
# or two coordinates leave this computer.
PLACE_FILE = Path(os.environ.get("OWLY_PLACE", Path.home() / ".owly" / "place.json"))
WEATHER_EVERY = 1800


def web_json(address, timeout=10):
    request = urllib.request.Request(address, headers={"User-Agent": "owly-bridge"})
    with urllib.request.urlopen(request, timeout=timeout) as reply:
        return json.loads(reply.read(200000))


def find_place(name):
    """The first match for a town or city, as {name, lat, lon}, or None."""
    query = urllib.parse.urlencode({"name": name, "count": 1, "language": "en", "format": "json"})
    found = (web_json("https://geocoding-api.open-meteo.com/v1/search?" + query).get("results") or [None])[0]
    if not found or "latitude" not in found or "longitude" not in found:
        return None
    return {"name": str(found.get("name", name))[:23], "lat": round(float(found["latitude"]), 3),
            "lon": round(float(found["longitude"]), 3)}


def place_message(place):
    if not place:
        return {"cmd": "place", "off": True}
    return {"cmd": "place", "name": str(place["name"])[:23], "lat": place["lat"], "lon": place["lon"]}


def weather_message(data):
    """Open-Meteo's forecast for today as the line Owly takes, or None if it is not what we asked for."""
    try:
        now, day = data["current"], data["daily"]
        return {"cmd": "weather", "t": int(round(float(now["temperature_2m"]) * 10)),
                "code": int(now["weather_code"]), "day": int(now.get("is_day", 1)),
                "hi": int(round(float(day["temperature_2m_max"][0]))),
                "lo": int(round(float(day["temperature_2m_min"][0]))),
                "rain": int(round(float(day["precipitation_probability_max"][0] or 0))),
                "wind": int(round(float(now.get("wind_speed_10m", 0))))}
    except (KeyError, IndexError, TypeError, ValueError):
        return None


def fetch_weather(place):
    query = urllib.parse.urlencode({
        "latitude": place["lat"], "longitude": place["lon"], "forecast_days": 1, "timezone": "auto",
        "current": "temperature_2m,weather_code,is_day,wind_speed_10m",
        "daily": "temperature_2m_max,temperature_2m_min,precipitation_probability_max"})
    return weather_message(web_json("https://api.open-meteo.com/v1/forecast?" + query))


def read_place():
    try:
        place = json.loads(PLACE_FILE.read_text())
        float(place["lat"]), float(place["lon"]), str(place["name"])
        return place
    except (OSError, ValueError, KeyError, TypeError):
        return None


def parse_here(text):
    """Latitude and longitude from what a computer's own location tool prints, or None."""
    numbers = re.findall(r"(-?\d{1,3}\.\d+)", text)
    if len(numbers) < 2:
        return None
    lat, lon = float(numbers[0]), float(numbers[1])
    return (lat, lon) if abs(lat) <= 90 and abs(lon) <= 180 and (lat or lon) else None


# The Mac's own Location Services, asked by a small program built once from this text (needs the
# Xcode command line tools, which `xcode-select --install` gives). The first run asks you to allow it.
WHERE_SWIFT = """import CoreLocation
import Foundation
final class Ask: NSObject, CLLocationManagerDelegate {
  let manager = CLLocationManager()
  override init() { super.init(); manager.delegate = self; manager.desiredAccuracy = kCLLocationAccuracyHundredMeters }
  func decide() {
    switch manager.authorizationStatus {
    case .notDetermined: manager.requestWhenInUseAuthorization()
    case .denied, .restricted:
      FileHandle.standardError.write(Data("denied\\n".utf8))
      exit(2)
    default: manager.requestLocation()
    }
  }
  func locationManagerDidChangeAuthorization(_ m: CLLocationManager) { decide() }
  func locationManager(_ m: CLLocationManager, didUpdateLocations l: [CLLocation]) {
    if let c = l.last { print("\\(c.coordinate.latitude) \\(c.coordinate.longitude) \\(Int(c.horizontalAccuracy))"); exit(0) }
  }
  func locationManager(_ m: CLLocationManager, didFailWithError e: Error) {
    let code = (e as NSError).code
    if code == 0 { return }  // no position yet: it tries again
    FileHandle.standardError.write(Data("error \\(code)\\n".utf8))
    exit(code == 1 ? 2 : 1)
  }
}
let ask = Ask()
RunLoop.main.run()
"""
WHERE_PLIST = """<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.owly.where</string>
<key>NSLocationUsageDescription</key><string>Owly shows the weather where this computer is.</string>
<key>NSLocationWhenInUseUsageDescription</key><string>Owly shows the weather where this computer is.</string>
</dict></plist>
"""
WHERE_TOOL = Path.home() / ".owly" / "owly-where"


def mac_where(build=False):
    """The location helper's path, building it first when asked and when there is a compiler."""
    if WHERE_TOOL.exists():
        return str(WHERE_TOOL)
    swiftc = shutil.which("swiftc") or output(["xcrun", "--find", "swiftc"])
    if not build or not swiftc:
        return None
    import tempfile
    print("Building a small location helper (once)...", file=sys.stderr)
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "where.swift").write_text(WHERE_SWIFT)
        (Path(folder) / "Info.plist").write_text(WHERE_PLIST)
        WHERE_TOOL.parent.mkdir(parents=True, exist_ok=True)
        done = subprocess.run([swiftc, "-O", str(Path(folder) / "where.swift"), "-o", str(WHERE_TOOL), "-Xlinker",
                               "-sectcreate", "-Xlinker", "__TEXT", "-Xlinker", "__info_plist", "-Xlinker",
                               str(Path(folder) / "Info.plist")], capture_output=True, text=True, timeout=240)
    if done.returncode:
        try:
            WHERE_TOOL.unlink()
        except OSError:
            pass
        print("Could not build it:", done.stderr.strip()[-300:], file=sys.stderr)
        return None
    return str(WHERE_TOOL)


def where_am_i(build=False):
    """This computer's own idea of where it is, as ((lat, lon), hint). It asks the system, never a website."""
    command, hint = None, ""
    if OS_NAME == "mac":
        tool = shutil.which("CoreLocationCLI")
        if tool:
            command = [tool, "-once", "-format", "%latitude %longitude"]
        elif mac_where(build):
            command = [mac_where()]
        hint = ("Run ~/.owly/owly-where once in Terminal and choose Allow, or turn it on in System Settings > "
                "Privacy & Security > Location Services. Without the Xcode command line tools "
                "(xcode-select --install), say a city instead.")
    elif OS_NAME == "windows":
        script = ("Add-Type -AssemblyName System.Device;$w=New-Object System.Device.Location.GeoCoordinateWatcher;"
                  "$w.Start();$t=0;while($w.Status -ne 'Ready' -and $t -lt 20){Start-Sleep -Milliseconds 500;$t++};"
                  "$c=$w.Position.Location;'{0} {1}' -f $c.Latitude,$c.Longitude")
        command = ["powershell", "-NoProfile", "-Command", script]
        hint = "Turn Location on in Windows settings, or say a city."
    else:
        tool = shutil.which("where-am-i") or next(
            (p for p in ("/usr/libexec/geoclue-2.0/demos/where-am-i", "/usr/lib/geoclue-2.0/demos/where-am-i")
             if os.path.exists(p)), None)
        command = [tool, "-t", "10"] if tool else None
        hint = "Install geoclue (its where-am-i), or say a city."
    if not command:
        return None, hint
    return parse_here(output(command, timeout=60) or ""), hint


def moved_far(place, lat, lon, km=2.0):
    """Whether (lat, lon) is more than `km` from the saved place: a flat-earth guess is plenty here."""
    dy = (lat - float(place["lat"])) * 111.0
    dx = (lon - float(place["lon"])) * 111.0 * max(0.2, abs(math.cos(math.radians(lat))))
    return dx * dx + dy * dy > km * km


def run_place(args):
    if args.off:
        try:
            PLACE_FILE.unlink()
        except OSError:
            pass
        to_daemon(place_message(None))
        print("Place forgotten.")
        return
    if args.here:
        found, hint = where_am_i(build=True)
        if not found:
            print("Could not tell where this computer is.", hint)
            sys.exit(1)
        lat, lon = found
        name = " ".join(args.name) or "Here"
        place = {"name": name[:23], "lat": round(lat, 3), "lon": round(lon, 3)}
        if args.follow:
            place["follow"] = True
    elif args.name:
        try:
            place = find_place(" ".join(args.name))
        except (OSError, ValueError) as error:
            print("Could not look it up:", error)
            sys.exit(1)
        if not place:
            print("No such place. Try the name of a nearby town.")
            sys.exit(1)
    else:
        place = read_place()
        print(f"Place: {place['name']} (near {place['lat']:.1f}, {place['lon']:.1f})" if place else "No place yet. Run: owly.py place CITY")
        return
    PLACE_FILE.parent.mkdir(parents=True, exist_ok=True)
    PLACE_FILE.write_text(json.dumps(place))
    to_daemon(place_message(place))
    print(f"Place: {place['name']} (near {place['lat']:.1f}, {place['lon']:.1f})")


# ---------------------------------------------------------------- the daemon
MAX_LINE = 5500  # the device drops a line of 6000 bytes or more
APP_PART = 1800  # characters of an app in one line, escaped or not


def wire_line(message):
    """A message as the device reads it. Text stays UTF-8: escaped, most scripts grow sixfold."""
    text = json.dumps(message, separators=(",", ":"), ensure_ascii=False)
    return (text + "\n").encode("utf-8", "replace")


def fitted(message):
    """The same answer with its oldest entries left off until the device can take it."""
    for key, least in (("flow", 3), ("log", 2), ("list", 1), ("flow", 0), ("log", 0)):
        while len(wire_line(message)) > MAX_LINE and len(message.get(key) or []) > least:
            message = {**message, key: message[key][:-1]}
    return message
class Daemon:
    def __init__(self):
        self.send_raw = None     # async function(bytes) while the device is connected
        self.game_watch = None   # the task that names the game in front, while Owly is a controller
        self.rx = b""
        self.pending = {}        # ask id -> (future, ask message)
        self.memory = {}         # last state per session/account, replayed after reconnect
        self.times = {}          # session -> [when its work began, when it ended or None]
        self.meta = {}           # model and context per session
        self.control = {}        # stop / message from the device, waiting for the session
        self.folders = set()     # Claude folders the hooks have mentioned
        self.accounts = set()    # names last announced
        self.tasks = {}          # session -> {task id: done}
        self.projects = {}       # session -> the folder it works in
        self.transcripts = {}    # session -> its transcript file, to notice an interrupt
        self.replies = {}        # session -> the last thing it said, in full
        self.flow = {}           # session -> the steps it took, oldest first
        self.said = {}           # session -> the last thing it wrote
        self.named = ""          # the Owlys in range last printed
        self.meter = TokenMeter()
        self.usage_due = None    # set when an agent finishes: the limits have just moved
        self.usage_known = False  # Claude Code is giving its own figures
        self.nudge = None        # set to look at what is playing now
        self.lock = None         # one message at a time; made on first use, inside the loop
        self.answer = None       # (what is awaited, future) while a sync asks the device something
        self.pushed = None       # (name, future) while an app is on its way to the device
        self.dirty = True        # notes or tasks may differ from the folder
        self.started = set()     # what start() has begun: Python drops a task that nobody holds

    def start(self, work):
        """Do this meanwhile."""
        task = asyncio.create_task(work)
        self.started.add(task)
        task.add_done_callback(self.started.discard)
        return task

    def forget(self, sid):
        """The session has ended."""
        self.memory.pop(("agent", sid), None)
        for kept in (self.times, self.flow, self.said, self.control, self.meta, self.projects, self.transcripts,
                     self.replies, self.tasks):
            kept.pop(sid, None)

    def time_work(self, before, now_is):
        """Note when a piece of work began and ended, so its clock survives a reconnect."""
        busy = ("running", "waiting")
        sid, working = now_is.get("sid"), now_is.get("state") in busy
        began, ended = self.times.get(sid, (None, None))
        new_task = now_is.get("task") != before.get("task")
        if working and (new_task or before.get("state") not in busy or not began):
            began, ended = time.time(), None
        elif not working and before.get("state") in busy:
            ended = time.time()
        self.times[sid] = [began, ended]

    async def send(self, message):
        if not self.send_raw:
            return False
        try:
            self.lock = self.lock or asyncio.Lock()  # before Python 3.10 a lock is tied to its loop
            async with self.lock:
                write = self.send_raw  # the link can drop while we wait our turn
                if not write:
                    return False
                await write(wire_line(message))
            return True
        except Exception as error:  # link dropped mid-write
            print("send failed:", error)
            return False

    def received(self, chunk):
        self.rx += chunk
        *lines, self.rx = self.rx.split(b"\n")
        for line in lines:
            try:
                message = json.loads(line)
            except ValueError:
                continue
            handle = self.HEARD.get(message.get("cmd")) if isinstance(message, dict) else None
            if handle:
                handle(self, message)

    def on_action(self, message):
        name = str(message.get("name", ""))
        if name.startswith("x") and name[1:].isdigit():
            self.start(self.custom(int(name[1:])))
        else:
            do_action(name)

    def on_dirty(self, message):
        self.dirty = True

    def on_synced(self, message):
        self.settle(self.answer, (message["cmd"], message.get("name")), message)

    def on_app_ok(self, message):
        self.settle(self.pushed, message.get("name"), message)

    def on_decision(self, message):
        waiting = self.pending.get(message.get("id"))
        if waiting and not waiting[0].done():
            waiting[0].set_result(message)

    @staticmethod
    def settle(awaited, what, message):
        """Hand the device's answer to whoever waits for just that. awaited: (what, future) or None."""
        if awaited and awaited[0] == what and not awaited[1].done():
            awaited[1].set_result(message)

    # What the device says, by its "cmd".
    HEARD = {
        "action": on_action,
        "seek": lambda self, message: self.start(seek(message.get("to"))),
        "mode": lambda self, message: self.start(self.change_mode(message.get("what"))),
        "halt": lambda self, message: self.take_control(message),
        "steer": lambda self, message: self.take_control(message),
        "changes": lambda self, message: self.start(self.about_project(message)),
        "copy": lambda self, message: self.start(self.about_project(message)),
        "open": lambda self, message: self.start(self.about_project(message)),
        # a town typed on Owly: look it up here and send the place and its weather
        "find": lambda self, message: self.start(self.find_for_device(str(message.get("name", ""))[:40])),
        "play": lambda self, message: self.play_mode(bool(message.get("on"))),
        "dirty": on_dirty,
        "sync": on_synced,
        "md": on_synced,
        "md_ok": on_synced,
        "app_ok": on_app_ok,
        "text": lambda self, message: to_clipboard(str(message.get("text", ""))[:200]),
        "permission": on_decision,
        "busy": on_decision,
    }

    async def connected(self):
        now = time.time()
        offset = int(time.localtime(now).tm_gmtoff)
        await self.send({"time": [int(now), offset]})
        await self.send({"cmd": "hello", "host": HOST, "os": OS_NAME})
        actions = load_actions()
        await self.send({"cmd": "actions", "list": [a["label"][:24] for a in actions],
                         "icons": [str(a.get("icon", ""))[:8] for a in actions]})
        for saved, message in list(self.memory.values()):
            message = dict(message)
            began, ended = self.times.get(message.get("sid"), (None, None))
            if message.get("cmd") == "agent" and began:
                message["ran"] = int((ended or now) - began)
            if message.get("cmd") == "agent" and message.get("sid") not in self.control:
                message["heard"] = True  # nothing of yours is still waiting here
            for key in ("h5in", "d7in"):
                if key in message:
                    message[key] = max(1, message[key] - int(now - saved))
            await self.send(message)

    async def custom(self, index):
        actions = load_actions()
        if index >= len(actions):
            return
        action = actions[index]
        print("running", action["label"])
        if "open" in action:  # like a key press: only speak up if it could not be done
            problem = await asyncio.to_thread(open_app, str(action["open"])[:200])
            if problem:
                await self.send({"cmd": "note", "app": "Deck", "title": action["label"][:40], "body": problem})
            return
        if "run" not in action:  # a key press: only speak up if it could not be done
            problem = await asyncio.to_thread(send_keys, action)
            if problem:
                await self.send({"cmd": "note", "app": "Deck", "title": action["label"][:40], "body": problem})
            return
        result = await asyncio.to_thread(run_custom, action)
        await self.send({"cmd": "note", "app": "Action", "title": action["label"][:40], "body": result})

    async def watch_media(self):
        """Tell the device what this computer is playing, when it changes."""
        sent, at = None, 0.0
        while True:
            track = await now_playing()
            if track:
                key = (track["title"], track["artist"], track["playing"], track.get("rep"), track.get("shuf"))
                drift = 0.0
                if sent and track["dur"]:  # without a length there is no position to follow
                    expected = sent[1] + (time.time() - at if sent[0][2] else 0)
                    drift = abs(track["pos"] - expected)
                if not sent or key != sent[0] or drift > 3:
                    modes = {k: track[k] for k in ("rep", "shuf") if k in track}  # not every player can say
                    await self.send({"cmd": "np", "title": str(track["title"])[:64],
                                     "artist": str(track["artist"])[:40], "app": str(track["app"])[:16],
                                     "playing": track["playing"], "dur": round(track["dur"]),
                                     "pos": round(track["pos"]), **modes})
                    sent, at = (key, track["pos"]), time.time()
            elif sent:
                await self.send({"cmd": "np", "title": "", "playing": False})
                sent = None
            try:
                await asyncio.wait_for(self.nudge.wait(), 2)  # a change you asked for does not wait out the two seconds
            except asyncio.TimeoutError:
                pass
            self.nudge.clear()

    async def find_for_device(self, name):
        """Owly was given a town to look up. Keep it, so the weather follows from now on, and say if it is not found."""
        try:
            place = await asyncio.to_thread(find_place, name)
        except (OSError, ValueError):
            return await self.send({"cmd": "did", "what": "place", "host": HOST, "problem": "No internet"})
        if not place:
            return await self.send({"cmd": "did", "what": "place", "host": HOST, "problem": "Not found"})
        await asyncio.to_thread(PLACE_FILE.parent.mkdir, parents=True, exist_ok=True)
        await asyncio.to_thread(PLACE_FILE.write_text, json.dumps(place))
        await self.send(place_message(place))
        try:
            message = await asyncio.to_thread(fetch_weather, place)
        except (OSError, ValueError):
            message = None
        if message:
            self.memory[("weather", "")] = (time.time(), message)
            await self.send(message)

    async def change_mode(self, what):
        """Shuffle or repeat, then say how it went, and show the new setting at once."""
        problem = await advance(what)
        if problem:
            await self.send({"cmd": "did", "what": "mode", "host": HOST, "problem": problem})
        elif self.nudge:
            await asyncio.sleep(0.4)  # the player takes a moment to say it changed
            self.nudge.set()

    async def ask_device(self, message):
        """Send one sync message and wait for its answer."""
        cmd = message["cmd"]
        name = {"sync": None, "tasks_put": "tasks"}.get(cmd, message.get("name"))
        kind = {"sync": "sync", "md_get": "md"}.get(cmd, "md_ok")
        future = asyncio.get_running_loop().create_future()
        self.answer = ((kind, name), future)
        if len(wire_line(message)) > MAX_LINE or not await self.send(message):
            return None
        try:
            return await asyncio.wait_for(future, 8)
        except asyncio.TimeoutError:
            return None

    async def push_app(self, name, text):
        """Send an app to the device and have it run there. Returns what went wrong, or ""."""
        pieces = [text[i:i + APP_PART] for i in range(0, len(text), APP_PART)] or [""]
        future = asyncio.get_running_loop().create_future()
        self.pushed = (name, future)
        for number, piece in enumerate(pieces):
            message = {"cmd": "app", "name": name, "part": number, "of": len(pieces), "text": piece}
            if len(wire_line(message)) > MAX_LINE or not await self.send(message):
                return "Owly is not connected"
        try:
            return str((await asyncio.wait_for(future, 8)).get("error", ""))
        except asyncio.TimeoutError:
            return "Owly did not answer: update its firmware, or pair this computer again"

    async def watch_notes(self):
        """Keep the chosen folder and the device in step, when either of them changes."""
        stamp = None
        self.dirty = True
        while True:
            await asyncio.sleep(2)
            try:
                folder = sync_config().get("folder")
                if not folder:
                    stamp = None
                    continue
                folder = Path(folder)
                if not self.dirty and folder_stamp(folder) == stamp:
                    continue
                self.dirty = False
                config = sync_config()
                state = config.setdefault("state", {}).setdefault(str(folder), {})
                did = await sync_folder(self.ask_device, folder, state)
                if did is None:
                    self.dirty = True  # no answer: try again
                    await asyncio.sleep(10)
                    continue
                for line in did:
                    print("notes:", line)
                latest = sync_config()  # the folder may have been changed meanwhile
                latest.setdefault("state", {})[str(folder)] = state
                save_text(SYNC_FILE, json.dumps(latest, indent=1))
                stamp = folder_stamp(folder)
            except (OSError, ValueError, KeyError, TypeError) as error:
                print("notes:", error)
                await asyncio.sleep(20)

    async def cancel_asks(self, message):
        """The question was answered at the computer: take it off the device."""
        for ask_id, (future, ask) in list(self.pending.items()):
            if ask.get("sid") != message.get("sid") or future.done():
                continue
            event = message.get("event")
            if event in ("Stop", "SessionEnd", "UserPromptSubmit") or (
                    event == "PostToolUse" and message.get("key") == ask.get("key")):
                future.set_result({})
                await self.send({"cmd": "cancel", "id": ask_id})

    def take_control(self, message):
        """Only the paired device reaches this: nothing on the local socket can queue one."""
        sid = str(message.get("sid", ""))
        wanted = self.control.setdefault(sid, {})
        wanted["at"] = time.time()
        if message.get("cmd") == "halt":
            wanted.pop("say", None)
            wanted["halt"] = True
        else:
            text = one_line(message.get("text"), 200)
            if text:
                wanted["say"] = text

    async def about_project(self, message):
        """The device asked about a session's project: what changed, its last reply, or to open it."""
        what, sid = message["cmd"], str(message.get("sid", ""))
        folder = self.projects.get(sid)
        if what == "changes":
            found = await asyncio.to_thread(git_changes, folder) if folder else {"error": "Wait for its next step"}
            every = found.pop("all", {})
            found["flow"] = flow_list(self.flow.get(sid, []), every)
            if folder:
                found["log"] = await asyncio.to_thread(git_log, folder)
            await self.send(fitted({"cmd": "changes", "sid": sid, **found}))
            return
        if what == "copy":
            text = self.replies.get(sid)
            done = bool(text) and await asyncio.to_thread(to_clipboard, text)
            problem = None if done else "Nothing to copy yet" if not text else "Could not copy"
        else:
            problem = await asyncio.to_thread(open_project, folder) if folder else "Wait for its next step"
        await self.send({"cmd": "did", "sid": sid, "what": what, "host": HOST, "problem": problem or ""})

    def deliver(self, sid, event):
        """What the hook that is asking should do. Each request is handed over once."""
        wanted = self.control.get(sid)
        if not wanted:
            return {}
        if time.time() - wanted["at"] > CONTROL_LIFE or event in ("UserPromptSubmit", "SessionEnd"):
            del self.control[sid]  # stale, or you have taken over at the computer
            return {}
        reply = {}
        if event == "Stop":  # it is stopping anyway, which also satisfies a stop
            if "say" in wanted:
                reply = {"say": wanted["say"]}
            del self.control[sid]
            return reply or {"halt": True}
        if wanted.pop("halt", False):
            reply = {"halt": True}
        elif event == "PostToolUse" and "say" in wanted:
            reply = {"say": wanted.pop("say")}
        if "say" not in wanted and "halt" not in wanted:
            del self.control[sid]
        return reply

    async def announce_accounts(self):
        """Say which accounts this computer is signed in to, so each gets its own card."""
        accounts = await asyncio.to_thread(claude_accounts, tuple(self.folders))
        names = set(account_names([email for _, email in accounts]).values())
        for gone in self.accounts - names:
            await self.send({"cmd": "usage", "agent": "claude", "acct": gone, "host": ""})
        self.accounts = names
        labels = account_names([email for _, email in accounts])
        for folder, email in accounts:
            used = await asyncio.to_thread(self.meter.total, folder)
            await self.send({"cmd": "usage", "agent": "claude", "acct": labels[email], "host": HOST,
                             "tok": used})

    async def watch_accounts(self):
        while True:
            await self.announce_accounts()
            await asyncio.sleep(30)

    def task_progress(self, message):
        """Count Claude's task list from the events that create and complete its tasks."""
        sid, step = message.get("sid"), message.pop("step", None)
        if message.get("event") == "UserPromptSubmit":
            done = self.tasks.get(sid, {})
            if done and all(done.values()):
                del self.tasks[sid]  # that list is finished: the next starts from nothing
        if not step:
            return
        tasks = self.tasks.setdefault(sid, {})
        finished = message.get("event") == "TaskCompleted"
        tasks[step.get("id")] = finished or tasks.get(step.get("id"), False)
        message["todo"] = {"done": sum(tasks.values()), "of": len(tasks),
                           "now": "" if finished else step.get("name", "")}

    async def take_meta(self, message):
        """Model and context arrive apart from the session state: join them."""
        sid = message.get("sid")
        meta = {k: message[k] for k in ("model", "ctx") if k in message}
        if self.meta.get(sid) == meta:
            return
        self.meta[sid] = meta
        known = self.memory.get(("agent", sid))
        if known:  # only who and how it is: repeating the task would start it over
            base = {k: v for k, v in known[1].items() if k in ("cmd", "agent", "acct", "host", "sid", "state")}
            await self.send({**base, **meta})

    async def watch_codexbar(self):
        tool = os.environ.get("OWLY_CODEXBAR") or shutil.which("codexbar")
        while tool:
            for provider in ("codex",) if self.usage_known else ("claude", "codex"):
                message = await asyncio.to_thread(codexbar_read, tool, provider)
                if message:
                    self.memory["usage", message["acct"]] = (time.time(), message)
                    await self.send(message)
            await asyncio.sleep(120)

    async def watch_claude_usage(self):
        """Keep the real limits of each signed-in account on the device."""
        program = await asyncio.to_thread(claude_program)
        while program:
            accounts = await asyncio.to_thread(claude_accounts, tuple(self.folders))
            names = account_names([email for _, email in accounts])
            for folder, email in accounts:
                limits = await asyncio.to_thread(claude_usage, program, folder)
                if limits is None:
                    print("usage limits: update Claude Code to have them shown")
                    return
                if limits:
                    self.usage_known = True
                    message = {"cmd": "usage", "agent": "claude", "acct": names[email], "host": HOST, **limits}
                    self.memory["usage", names[email]] = (time.time(), message)
                    await self.send(message)
            await asyncio.sleep(45)  # never more often than this
            try:
                await asyncio.wait_for(self.usage_due.wait(), 135)
            except asyncio.TimeoutError:
                pass
            self.usage_due.clear()

    async def watch_presence(self):
        """Tell the device whether you are at this computer: at once when that changes."""
        told, active = 0.0, None
        while True:
            idle = await asyncio.to_thread(idle_seconds)
            if idle is None:
                return
            if self.send_raw and ((idle < 5) != active or time.time() - told > 20):
                if await self.send({"cmd": "presence", "idle": int(idle)}):
                    told, active = time.time(), idle < 5
            await asyncio.sleep(2)

    async def watch_interrupts(self):
        """A turn you stop with Esc sends no Stop: say so, so that the device does not keep a dot breathing."""
        while True:
            await asyncio.sleep(3)
            now = time.time()
            for key, (saved, message) in list(self.memory.items()):
                path = self.transcripts.get(key[1]) if key[0] == "agent" else None
                if not path or message.get("state") != "running" or now - saved < 3:
                    continue
                if await asyncio.to_thread(was_interrupted, path):
                    wire = {**message, "state": "idle", "msg": "Interrupted"}
                    self.memory[key] = (now, wire)
                    self.time_work(message, wire)
                    await self.send(wire)

    async def watch_weather(self):
        """Keep the weather for your place fresh on Owly: on each new link, then every half hour."""
        link, due, retry, followed = None, 0.0, 0.0, 0.0
        while True:
            await asyncio.sleep(10)
            now, place = time.time(), await asyncio.to_thread(read_place)
            if not (self.send_raw and place and now >= retry):
                continue
            if self.send_raw is link and now < due and not place.get("follow"):
                continue
            try:
                if place.get("follow") and now - followed > 600:  # a laptop moves: ask its own location again
                    followed = now
                    found, _ = await asyncio.to_thread(where_am_i)
                    if found and moved_far(place, *found):
                        place = {**place, "lat": round(found[0], 3), "lon": round(found[1], 3)}
                        await asyncio.to_thread(PLACE_FILE.write_text, json.dumps(place))
                        due = 0.0
                if self.send_raw is link and now < due:
                    continue
                await self.send(place_message(place))
                message = await asyncio.to_thread(fetch_weather, place)
            except (OSError, ValueError) as error:  # offline for now
                print("weather:", error)
                message = None
            if message and await self.send(message):
                link, due = self.send_raw, now + WEATHER_EVERY
            else:
                retry = now + 120

    async def local_client(self, reader, writer):
        """One line from a hook, the status line or a command on this computer."""
        async def answer(reply):
            writer.write((json.dumps(reply) + "\n").encode())
            await writer.drain()

        try:
            message = json.loads(await asyncio.wait_for(reader.readline(), 5))
            what = message.get("cmd")
            if what == "ask":
                await answer(await self.ask_owner(message))
            elif what == "meta":
                await self.take_meta(message)
            elif what == "app":
                await answer({"error": await self.push_app(str(message.get("name", "")), str(message.get("text", "")))})
            else:
                await self.pass_on(message, answer)
        except (ValueError, KeyError, OSError, asyncio.TimeoutError):
            pass
        finally:
            writer.close()

    async def ask_owner(self, message):
        """Put a question on the device. Returns the answer, or {} if none came in time."""
        future = asyncio.get_running_loop().create_future()
        self.pending[message["id"]] = (future, message)
        reply = {}
        if await self.send({k: v for k, v in message.items() if k not in ("sid", "key", "wait")}):
            try:
                reply = await asyncio.wait_for(future, float(message.get("wait", 30)))
            except asyncio.TimeoutError:
                await self.send({"cmd": "cancel", "id": message["id"]})
        self.pending.pop(message["id"], None)
        return reply

    # Said by the hooks for this computer only, and never sent to the device.
    PRIVATE = ("event", "key", "want", "folder", "cwd", "tp", "full", "made", "said")

    async def pass_on(self, message, answer):
        """News for the device. What only this computer needs is kept here."""
        await self.cancel_asks(message)
        if message.get("event") == "Stop" and self.usage_due:
            self.usage_due.set()
        self.task_progress(message)
        self.keep_private(message)
        wire = {k: v for k, v in message.items() if k not in self.PRIVATE}
        if message.get("cmd") == "agent":
            reply = self.deliver(message.get("sid"), message.get("event"))
            if message.get("want"):  # answer the hook first: the radio can take a moment
                await answer(reply)
            if reply:
                wire["heard"] = True
                if reply.get("say") and message.get("event") == "Stop":
                    wire["state"] = "running"  # it carries on instead of finishing
            wire = self.remember_agent(wire)
        elif message.get("cmd") == "usage":
            self.memory["usage", wire.get("acct")] = (time.time(), wire)
        await self.send(wire)

    def keep_private(self, message):
        sid, said = message.get("sid"), message.get("said")
        if message.get("folder"):
            self.folders.add(str(message["folder"]))
        for name, kept in (("cwd", self.projects), ("tp", self.transcripts), ("full", self.replies)):
            if message.get(name):
                kept[sid] = str(message[name])
        if said and self.said.get(sid) != said:
            self.said[sid] = said
            add_step(self.flow.setdefault(sid, []), "say", said)
        if message.get("made"):
            add_step(self.flow.setdefault(sid, []), *message["made"])

    def remember_agent(self, wire):
        """Keep how the session is, for the next connection. Returns what to send now."""
        sid = wire.get("sid")
        if wire.get("state") == "gone":
            self.forget(sid)
            return wire
        before = self.memory.get(("agent", sid), (0, {}))[1]
        kept = {k: v for k, v in {**before, **wire}.items() if k != "heard"}
        self.memory["agent", sid] = (time.time(), kept)
        self.time_work(before, kept)
        return {**wire, **self.meta.get(sid, {})}

    def play_mode(self, on):
        """Owly says when it starts and stops being a controller."""
        if on and not self.game_watch:
            self.game_watch = self.start(self.watch_games())
        elif not on and self.game_watch:
            self.game_watch.cancel()
            self.game_watch = None

    async def watch_games(self):
        """While Owly is a controller, say which game is in front. Only names that look
        like games are sent."""
        last = ""
        while True:
            name = await asyncio.to_thread(foreground_app)
            if name != last and any(word in name.lower() for word in GAME_WORDS):
                last = name
                await self.send({"cmd": "game", "name": name[:28]})
            await asyncio.sleep(3)

    async def find_owly(self, code):
        """(device, name) of the Owly to talk to, or (None, ""). Without a code there must be only one in range."""
        from bleak import BleakScanner

        if code:  # answers as soon as yours is heard
            device = await BleakScanner.find_device_by_filter(
                lambda d, adv: owly_code(owly_name(d, adv)) == code, timeout=10)
            return device, (device.name or "Owly") if device else ""
        owlys = await owlys_in_range()
        name = pick_owly(sorted(owlys), "")
        names = ", ".join(sorted(owlys))
        if name not in owlys and len(owlys) > 1 and names != self.named:
            self.named = names
            print(f"Several Owlys in range: {names}. Choose yours: owly.py device CODE")
        return owlys.get(name), name

    async def stay_connected(self, device, name, code):
        """Connect, and stay until the link drops."""
        from bleak import BleakClient

        gone = asyncio.Event()
        async with BleakClient(device, disconnected_callback=lambda _: gone.set()) as link:
            # Encrypted characteristic: the first time, the OS asks for the passkey.
            await link.start_notify(NUS_TX, lambda _, data: self.received(bytes(data)))
            rx = link.services.get_characteristic(NUS_RX)

            async def write(data):
                size = max(20, rx.max_write_without_response_size)
                for i in range(0, len(data), size):
                    await link.write_gatt_char(rx, data[i:i + size], response=True)

            self.send_raw = write
            print("connected to", name or device.name)
            if not code:
                keep_code(owly_code(name))  # it paired, so it is yours
            await self.connected()
            watching = [self.start(watch()) for watch in (self.watch_media, self.watch_accounts, self.watch_notes)]
            try:
                await gone.wait()
            finally:
                for task in watching:
                    task.cancel()
            print("disconnected")

    async def bluetooth(self):
        while True:
            try:
                code = chosen_code()
                device, name = await self.find_owly(code)
                if device:
                    await self.stay_connected(device, name, code)
            except Exception as error:  # each system's Bluetooth fails in its own ways: say so, and try again
                print("bluetooth:", error)
                print("If this is a pairing or authentication error, pair the device in your "
                      "system's Bluetooth settings first (see README).")
                await asyncio.sleep(5)
            finally:
                self.play_mode(False)
                self.send_raw = None

    async def usb(self, port):
        """Same messages over the USB cable, for testing without Bluetooth."""
        import serial  # pyserial

        link = serial.Serial()
        link.port, link.baudrate, link.timeout = port, 115200, 0.1
        link.dtr = link.rts = False  # do not reset the board on open
        link.open()

        async def write(data):
            link.write(data)

        self.send_raw = write
        print("connected over USB", port)
        await self.connected()
        self.start(self.watch_notes())
        while True:
            chunk = await asyncio.to_thread(link.read, 256)
            if chunk:
                self.received(chunk)

    async def main(self, serial_port):
        self.usage_due = asyncio.Event()
        self.nudge = asyncio.Event()
        server = await asyncio.start_server(self.local_client, "127.0.0.1", PORT, limit=1 << 20)  # a whole reply fits
        async with server:
            for watch in (self.watch_codexbar,  # ends at once without it
                          self.watch_claude_usage, self.watch_presence, self.watch_interrupts, self.watch_weather):
                self.start(watch())
            if not keys_allowed():
                print("Deck key shortcuts are off.", keys_help())
            await (self.usb(serial_port) if serial_port else self.bluetooth())


# ---------------------------------------------------------------- MCP: any AI app can play with Owly
MCP_APP = ("A Lua app for a 320x210 touch screen. Loop: owly.cls(colour), draw, owly.flip(). Calls: "
           "owly.disc(x,y,r,colour), circle(x,y,r,colour), fill(x,y,w,h,colour,round), line(x1,y1,x2,y2,colour,width), "
           "text(x,y,text,colour,size,centred), tilt() -> x,y,z, touch() -> x,y, tapped(), tone(hz,ms), buzz(ms), "
           "light(0xRRGGBB,ms), wait(ms). Colours are 0xRRGGBB. The owner leaves with the left circle.")


def mcp_tool(tool, about, /, **fields):
    return {"name": tool, "description": about, "inputSchema": {
        "type": "object", "properties": {k: {"type": "string", "description": v} for k, v in fields.items()},
        "required": list(fields)}}


MCP_TOOLS = [
    mcp_tool("owl_notify", "Put a short message on the owner's Owly, a desk pet with a screen.",
             title="Up to 40 characters", body="Up to 160 characters"),
    mcp_tool("owl_ask", "Ask the owner a yes or no question on Owly and wait up to 60 seconds. Owly shows "
             "'Allow <action>?' with the detail under it.", action="One or two words", detail="What exactly, briefly"),
    mcp_tool("owl_run_app", "Write an app and run it on Owly: a game, an animation, a reminder. " + MCP_APP,
             name="Short name, letters and digits", code="The whole Lua program"),
]


def mcp_call(name, given, who="mcp"):
    """Carries out one tool. Returns what to tell the model; raises ValueError with why it could not."""
    if name not in [tool["name"] for tool in MCP_TOOLS]:
        raise ValueError(f"There is no tool {name}")
    if not daemon_up():
        raise ValueError("The Owly bridge is not running on this computer: start it with owly.py run")

    def text(key, limit):
        return str(given.get(key, ""))[:limit]

    if name == "owl_notify":
        to_daemon({"cmd": "note", "app": "AI" if who == "mcp" else who.title(), "title": text("title", 40), "body": text("body", 160)})
        return "Sent. Owly shows it if it is connected."
    if name == "owl_ask":
        reply = to_daemon({"cmd": "ask", "id": uuid.uuid4().hex[:12], "agent": who, "host": HOST,
                           "tool": text("action", 20), "hint": text("detail", 120), "wait": 60}, wait=60)
        return {"once": "yes", "deny": "no"}.get((reply or {}).get("decision"), "no answer")
    code = str(given.get("code", ""))
    if not code.strip() or len(code.encode("utf-8")) > APP_LIMIT:
        raise ValueError("The program is empty or over 24 KB")
    # its own prefix, so that it can never replace an app the owner wrote
    app = who + "-" + (re.sub(r"[^A-Za-z0-9_-]", "", text("name", 20)) or "app") + ".lua"
    problem = send_app(app, code)
    if problem:
        raise ValueError(problem)
    return f"{app} is running on Owly."


def mcp_reply(request):
    """The answer to one JSON-RPC request, or None for a notification."""
    method, params = request.get("method"), request.get("params") or {}
    if "id" not in request:
        return None
    answer = {"jsonrpc": "2.0", "id": request["id"]}
    if method == "initialize":
        answer["result"] = {"protocolVersion": params.get("protocolVersion", "2025-06-18"), "capabilities": {"tools": {}},
                            "serverInfo": {"name": "owly", "version": "1"}}
    elif method == "tools/list":
        answer["result"] = {"tools": MCP_TOOLS}
    elif method == "tools/call":
        try:
            said, failed = mcp_call(params.get("name"), params.get("arguments") or {}), False
        except ValueError as error:
            said, failed = str(error), True
        answer["result"] = {"content": [{"type": "text", "text": said}], "isError": failed}
    elif method == "ping":
        answer["result"] = {}
    else:
        answer["error"] = {"code": -32601, "message": "Method not found"}
    return answer


def run_mcp(_args=None):
    """Serves MCP on standard input and output: one JSON message a line."""
    for line in sys.stdin.buffer:
        try:
            answer = mcp_reply(json.loads(line.decode("utf-8", "replace")))
        except (ValueError, AttributeError):
            continue
        if answer:
            sys.stdout.write(json.dumps(answer) + "\n")  # ASCII only, so no code page can spoil it
            sys.stdout.flush()


MUSE_DIR = Path.home() / ".owly" / "muse"
MUSE_GUIDE = """# Owly

Owly is a desk pet with a small touch screen that sits beside its owner. Use it for what the owner should see or decide
right away: a finished job, a reminder, a yes or no. Keep the words few. `owly.run_app` puts a small program on the
screen; the owner has to allow each one with a tap, so say in chat what it will do first. If Owly does not answer, its
bridge is not running or it is out of reach: tell the owner rather than trying again."""


class MuseCommands:
    """What Muse may do: the three things any AI app may, and nothing else on this computer."""
    NAMES = {tool["name"].replace("owl_", "owly.", 1): tool for tool in MCP_TOOLS}

    def specs(self, **_):
        return {name: {"description": tool["description"], "required": tool["inputSchema"]["properties"],
                       "optional": {}, "timeout_ms": 140000} for name, tool in self.NAMES.items()}

    def run(self, name, params, timeout_ms=None, **_):
        if name not in self.NAMES:
            return {"ok": False, "error": f"Owly has no command {name}"}
        try:
            # Nobody watches what Muse sends as they would in an AI app on this computer, so a program needs a yes.
            if name == "owly.run_app" and mcp_call("owl_ask", {"action": "Muse app", "detail": params.get("name", "")},
                                                   "muse") != "yes":
                raise ValueError("The owner did not allow it")
            return {"ok": True, "payload": {"result": mcp_call(self.NAMES[name]["name"], params, "muse")}}
        except ValueError as error:
            return {"ok": False, "error": str(error)}


def run_muse(args):
    """Makes Owly a gadget of the owner's own Muse, with Meta's client and the owner's own SDK token."""
    if not sys.platform.startswith("linux"):
        sys.exit("Meta's gadget client needs Linux, such as a Raspberry Pi, with Owly's bridge running on it.")
    MUSE_DIR.mkdir(parents=True, exist_ok=True)
    MUSE_DIR.chmod(0o700)
    for name, value in (("STATE_DIR", MUSE_DIR), ("SOCKET", MUSE_DIR / "socket")):  # apart from any gadget of Meta's
        os.environ["MUSEGADGET_" + name] = str(value)
    try:
        from musegadget import config, identity, pair, service
    except ImportError as error:
        sys.exit(f"Meta's gadget client is not installed for this Python ({error}). See docs/AUTOMATION.md.")
    token = MUSE_DIR / config.SDK_TOKEN_FILE
    if args.token:
        import getpass
        with open(os.open(token, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f:
            f.write(getpass.getpass("Your SDK token, from gadgets.muse.ai/settings/sdk-tokens: ").strip())
    try:
        key = config.sdk_token()
    except ValueError as error:
        sys.exit(f"{error}\nRun: owly.py muse --token")
    if not key:
        sys.exit("Muse needs an SDK token of your own. Read gadgets.muse.ai/sdk-terms, then run: owly.py muse --token")
    if args.pair or not (MUSE_DIR / config.PAIRING_FILE).exists():
        def tell(window):
            print(f"In the Muse app, allow community devices, add a device and choose {window.ble_name}.\n"
                  "Muse will be able to show messages, ask you questions and offer apps on Owly, and nothing else here.")
        try:
            result = pair.pair(on_open=tell, force=args.pair)
        except pair.BluetoothUnavailable as error:
            sys.exit(str(error))
        if result.outcome is not pair.PairOutcome.PAIRED:
            sys.exit(f"Not paired: {result.sdk_token_problem or result.outcome.value.replace('_', ' ')}")
    print("Owly is a gadget of your Muse. Stop with Ctrl-C.")

    def owly_service(**given):
        return service.Service(display_name="Owly", model_id="owly-core2", model_name="Owly on M5Stack Core2",
                               guide=MUSE_GUIDE, **given)
    service.run_service(identity.load_or_create(), MuseCommands(), key, owly_service)


def run_daemon(args):
    try:
        asyncio.run(Daemon().main(args.serial))
    except KeyboardInterrupt:
        pass


def run_notify(args):
    to_daemon({"cmd": "note", "app": args.app[:12], "title": args.title[:40], "body": args.body[:160]})


def run_send(args):
    to_daemon(agent_message(args.agent, account_label(args.agent, args.account), args.sid or args.agent,
                            args.state, args.msg))


def parser():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--version", action="version", version="Owly bridge, made by Sumit (vilaksh01): https://github.com/vilaksh01/Owly-Bot")
    sub = p.add_subparsers(dest="do", required=True)

    def command(name, run, **about):
        s = sub.add_parser(name, **about)
        s.set_defaults(run=run)
        return s

    s = command("run", run_daemon)
    s.add_argument("--serial", metavar="PORT", help="use the USB cable instead of Bluetooth")

    s = command("autostart", run_autostart)
    s.add_argument("--remove", action="store_true")

    s = command("device", run_device, help="which Owly this computer talks to")
    s.add_argument("code", nargs="?", help="the four characters after \"Owly\" in its name")
    s.add_argument("--forget", action="store_true")

    s = command("notes", run_notes, help="keep Owly's notes and to-do list in a folder")
    s.add_argument("folder", nargs="?", help="for example a folder inside your Obsidian vault")
    s.add_argument("--off", action="store_true")

    s = command("place", run_place, help="where you are, for the weather and the map on Owly")
    s.add_argument("name", nargs="*", help="a town or city; with --here, what to call this place")
    s.add_argument("--here", action="store_true", help="ask this computer's own location service")
    s.add_argument("--follow", action="store_true", help="with --here: keep following this computer as it moves")
    s.add_argument("--off", action="store_true")

    s = command("notify", run_notify)
    s.add_argument("--app", default=HOST)
    s.add_argument("--title", required=True)
    s.add_argument("--body", default="")

    s = command("hook", run_hook)
    s.add_argument("agent", choices=["claude", "codex"])
    s.add_argument("--account")
    s.add_argument("--wait", type=int, default=30)

    s = command("statusline", run_statusline)
    s.add_argument("--account")
    s.add_argument("--wrap", metavar="COMMAND")

    command("mcp", run_mcp, help="let an AI app play with Owly: an MCP server on standard input and output")
    s = command("muse", run_muse, help="make Owly a gadget of your own Muse (Linux, with Meta's client)")
    s.add_argument("--token", action="store_true", help="type in your own SDK token, and keep it on this computer")
    s.add_argument("--pair", action="store_true", help="pair again")
    command("doctor", run_doctor, help="check the bridge, the device and the hooks, and say how to fix each")

    s = command("install", run_install)
    s.add_argument("agent", choices=["claude", "codex"])
    s.add_argument("--account", help="fixed label; by default Claude's signed-in name is used")
    s.add_argument("--config-dir", help="for extra accounts kept in separate config folders")
    s.add_argument("--wait", type=int, default=30,
                   help="seconds to wait for Approve/Deny on the device; 0 turns it off")
    s.add_argument("--uninstall", action="store_true")

    s = command("send", run_send)
    s.add_argument("--agent", required=True)
    s.add_argument("--account")
    s.add_argument("--state", choices=["running", "waiting", "done", "idle", "gone"],
                   default="waiting")
    s.add_argument("--msg", default="")
    s.add_argument("--sid", help="tell apart two tasks of one agent")

    s = command("watch", run_watch, help="run a Lua app on Owly each time you save it")
    s.add_argument("file")
    s.add_argument("--once", action="store_true", help="send it once and stop")
    s.add_argument("--host", default="", help="send over Wi-Fi to this address, such as owly-3a7f.local")
    s.add_argument("--pin", default="", help="the PIN on Owly's Wi-Fi screen (or set OWLY_PIN)")
    s = command("add", run_add, help="add an app from a file or an https address, after showing it")
    s.add_argument("source")
    s.add_argument("--host", default="", help="send over Wi-Fi instead of through the bridge")
    s.add_argument("--pin", default="")

    s = command("game", run_game, help="name the game you are about to play in Play mode")
    s.add_argument("name")
    s.add_argument("--ai", action="store_true", help="ask Claude which control suits it")

    s = command("wrap", run_wrap)
    s.add_argument("--agent", required=True)
    s.add_argument("--account")
    s.add_argument("command", nargs=argparse.REMAINDER)
    return p


def main():
    args = parser().parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
