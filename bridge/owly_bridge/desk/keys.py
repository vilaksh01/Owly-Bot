# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Pressing keys and typing, on each system."""

import json
import os
import re
import shutil
import subprocess

from owly_bridge.system import OS_NAME, output

MAC_CODES = {
    "enter": 36,
    "esc": 53,
    "tab": 48,
    "space": 49,
    "backspace": 51,
    "delete": 117,
    "up": 126,
    "down": 125,
    "left": 123,
    "right": 124,
    "print": 105,
}
MAC_CODES.update(zip((f"f{n}" for n in range(1, 13)), (122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111)))
MAC_CODES.update(zip("1234567890", (18, 19, 20, 21, 23, 22, 26, 28, 25, 29)))
# Punctuation by key, not as typed text: macOS ignores a typed ` or / while Control or Command is held.
MAC_CODES.update({"`": 50, "-": 27, "=": 24, "[": 33, "]": 30, ";": 41, "'": 39, ",": 43, ".": 47, "/": 44, "\\": 42})
MAC_HELD = {"cmd": "command down", "shift": "shift down", "ctrl": "control down", "alt": "option down"}
X_NAMES = {
    "enter": "Return",
    "esc": "Escape",
    "tab": "Tab",
    "space": "space",
    "backspace": "BackSpace",
    "delete": "Delete",
    "up": "Up",
    "down": "Down",
    "left": "Left",
    "right": "Right",
    "print": "Print",
    "cmd": "super",
    "win": "super",
    "`": "grave",
    "-": "minus",
    "=": "equal",
    "[": "bracketleft",
    "]": "bracketright",
    ";": "semicolon",
    "'": "apostrophe",
    ",": "comma",
    ".": "period",
    "/": "slash",
    "\\": "backslash",
}
X_NAMES.update({f"f{n}": f"F{n}" for n in range(1, 13)})
WIN_CODES = {
    "enter": 0x0D,
    "esc": 0x1B,
    "tab": 0x09,
    "space": 0x20,
    "backspace": 0x08,
    "delete": 0x2E,
    "up": 0x26,
    "down": 0x28,
    "left": 0x25,
    "right": 0x27,
    "print": 0x2C,
    "shift": 0x10,
    "ctrl": 0x11,
    "alt": 0x12,
    "cmd": 0x5B,
    "win": 0x5B,
}
WIN_CODES.update({f"f{n}": 0x6F + n for n in range(1, 13)})


def keys_of(spec):
    parts = [p.strip().lower() for p in str(spec).split("+") if p.strip()]
    return [("cmd" if OS_NAME == "mac" else "ctrl") if p == "mod" else p for p in parts]


def checked(command):
    done = subprocess.run(command, capture_output=True, text=True, timeout=10, check=False)
    if done.returncode != 0:
        raise OSError((done.stderr or "failed").strip()[:120])


# Wayland desktops (Ubuntu's default) refuse xdotool: ydotool types there, through its own daemon.
EVDEV = {
    "ctrl": 29,
    "shift": 42,
    "alt": 56,
    "cmd": 125,
    "win": 125,
    "enter": 28,
    "esc": 1,
    "tab": 15,
    "space": 57,
    "backspace": 14,
    "delete": 111,
    "up": 103,
    "down": 108,
    "left": 105,
    "right": 106,
    "print": 99,
    "`": 41,
    "-": 12,
    "=": 13,
    "[": 26,
    "]": 27,
    ";": 39,
    "'": 40,
    "\\": 43,
    ",": 51,
    ".": 52,
    "/": 53,
}
EVDEV.update(
    {
        letter: code
        for row, first in (("qwertyuiop", 16), ("asdfghjkl", 30), ("zxcvbnm", 44))
        for code, letter in enumerate(row, first)
    }
)
EVDEV.update({f"f{n}": code for n, code in enumerate((59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 87, 88), 1)})


def linux_tool():
    wayland = bool(os.environ.get("WAYLAND_DISPLAY"))
    for tool in ("ydotool", "xdotool") if wayland else ("xdotool", "ydotool"):
        if shutil.which(tool):
            return tool
    raise OSError("install ydotool" if wayland else "install xdotool")


def press(spec):
    """Press one shortcut in whatever app is in front."""
    *held, key = keys_of(spec)
    if OS_NAME == "mac":
        using = ", ".join(MAC_HELD[m] for m in held if m in MAC_HELD)
        what = f"key code {MAC_CODES[key]}" if key in MAC_CODES else f"keystroke {json.dumps(key[0])}"
        checked(
            [
                "osascript",
                "-e",
                f'tell application "System Events" to {what}' + (f" using {{{using}}}" if using else ""),
            ]
        )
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
