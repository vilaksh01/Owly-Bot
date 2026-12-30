# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What differs between a Mac, Windows and Linux: running a command, the clipboard, the app in front, being away."""

import ctypes
import os
import platform
import re
import shutil
import socket
import subprocess
import sys
from pathlib import Path

HOST = os.environ.get("OWLY_HOST", socket.gethostname().split(".")[0])[:32]
OS_NAME = {"Darwin": "mac", "Windows": "windows"}.get(platform.system(), "linux")


def to_clipboard(text):
    tools = {"mac": [["pbcopy"]], "windows": [["clip"]], "linux": [["wl-copy"], ["xclip", "-selection", "clipboard"]]}[
        OS_NAME
    ]
    for command in tools:
        if shutil.which(command[0]):
            # Windows' clip reads UTF-16; the others take UTF-8 whatever the locale says.
            data = text.encode("utf-16" if OS_NAME == "windows" else "utf-8", "replace")
            return subprocess.run(command, input=data, check=False).returncode == 0
    print("no clipboard tool found (install wl-clipboard or xclip)")
    return False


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
        said = output(
            [
                "gdbus",
                "call",
                "--session",
                "--dest",
                "org.gnome.Mutter.IdleMonitor",
                "--object-path",
                "/org/gnome/Mutter/IdleMonitor/Core",
                "--method",
                "org.gnome.Mutter.IdleMonitor.GetIdletime",
            ]
        )
        found = re.search(r"uint64 (\d+)", said)
        return int(found[1]) / 1000 if found else None
    except (OSError, AttributeError, ValueError):
        return None


def output(command, timeout=3):
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout, check=False)
        return done.stdout.strip() if done.returncode == 0 else ""
    except (OSError, subprocess.TimeoutExpired):
        return ""


def run_ok(command, timeout=6):
    """(worked, what it said when it did not): a player that is asked and does nothing should be heard."""
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout, check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        return False, str(error)[:60]
    return done.returncode == 0, (done.stderr or done.stdout).strip().splitlines()[-1][:60] if done.returncode else ""


def foreground_app():
    """Name of the program in front (window title on Windows and Linux), or ""."""
    try:
        if sys.platform == "darwin":
            front = subprocess.run(
                ["lsappinfo", "front"], capture_output=True, text=True, timeout=3, check=False
            ).stdout.strip()
            if not front or front.startswith("!!"):  # "!!none": nothing is in front, as when the screen is locked
                return ""
            out = subprocess.run(
                ["lsappinfo", "info", "-only", "name", front], capture_output=True, text=True, timeout=3, check=False
            ).stdout
            return out.split("=")[-1].strip().strip('"')
        if os.name == "nt":
            import ctypes

            user32 = ctypes.windll.user32
            title = ctypes.create_unicode_buffer(200)
            user32.GetWindowTextW(user32.GetForegroundWindow(), title, 200)
            return title.value
        return subprocess.run(
            ["xdotool", "getactivewindow", "getwindowname"], capture_output=True, text=True, timeout=3, check=False
        ).stdout.strip()
    except (OSError, subprocess.SubprocessError, AttributeError):
        return ""


def save_text(path, text):
    """Whole or not at all: a half-written note is worse than an old one."""
    path.parent.mkdir(parents=True, exist_ok=True)
    draft = path.with_name("." + path.name + ".tmp")
    draft.write_bytes(text.encode("utf-8"))
    os.replace(draft, path)


def program():
    """The file to run to start this program again: the packed one, or the one beside the package."""
    here = Path(__file__).resolve()
    return next((path for path in here.parents if path.is_file()), here.parent.parent / "owly.py")
