# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Notes and tasks in a folder.

Owly's notes are Markdown files, and its to-do list is one too (To-do.md), so a folder inside an Obsidian vault, iCloud
Drive or Dropbox carries them to your other devices.
"""

import calendar
import json
import os
import re
import time
from pathlib import Path

from owly_bridge.system import save_text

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
    """ "2026-12-21", "09:00" -> the device's local seconds. It keeps wall time, not UTC."""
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
            tasks[task_key(found[2])] = [
                found[2],
                int(found[1] != " "),
                due_stamp(found[3], found[4]) if found[3] else 0,
            ]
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
            indent = line[: len(line) - len(line.lstrip())]
            old = (int(found[1] != " "), due_stamp(found[3], found[4]) if found[3] else 0)
            lines.append(line if old == tuple(tasks[key][1:]) else indent + task_line(*tasks[key]))
    new = [task_line(*task) for key, task in tasks.items() if key not in seen]
    if new:
        last = max((i for i, line in enumerate(lines) if TASK_LINE.match(line)), default=len(lines) - 1)
        lines[last + 1 : last + 1] = new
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
    """One note, by the hashes of the device's copy (`theirs`), of the folder's, and of the last one agreed on (`was`).

    `mine` is (hash, bytes). A hash is None where there is no such note. Returns the hash agreed on now, or None.
    """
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
    print(
        f"Notes and to-dos sync with {folder}"
        if folder
        else "Notes are not syncing. Choose a folder, for example one inside your Obsidian vault:\n"
        "  owly.py notes ~/Documents/MyVault/Owly"
    )
