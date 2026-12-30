# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A session's project: what changed, its commits, and opening it.

The folder always comes from the agent's own hooks, never from the device, which only says which session it means.
"""

import os
import shutil
import subprocess
import time

from owly_bridge.system import OS_NAME
from owly_bridge.text import ago, one_line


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
            done = subprocess.run(git + list(command), capture_output=True, timeout=5, check=False)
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
    return {
        "all": {path: (about[1], about[2]) for path, about in files.items()},
        "files": len(files),
        "add": added,
        "del": removed,
        "branch": (ask("branch", "--show-current") or "").strip()[:24],
        "list": [[short_path(path), *about] for path, about in most],
    }


def git_log(folder, most=8):
    """The last commits, newest first: [short hash, subject, how long ago, branch or tag]."""
    try:
        done = subprocess.run(
            [
                "git",
                "-C",
                folder,
                "--no-optional-locks",
                "-c",
                "core.fsmonitor=false",
                "log",
                "--no-show-signature",
                f"-{most}",
                "--format=%h%x1f%s%x1f%ct%x1f%D",
            ],
            capture_output=True,
            timeout=5,
            check=False,
        )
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
