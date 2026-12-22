# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Notes and to-do sync, against a stand-in for the device. Run: python test/test_notes.py"""
import asyncio
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "bridge"))
import owly

# Files exactly as written, whatever the system's own idea of a line ending or an encoding is.
def _write(self, text, encoding="utf-8"):
    self.write_bytes(text.encode(encoding))


Path.write_text = _write
Path.read_text = lambda self, encoding="utf-8": self.read_bytes().decode(encoding)

results = []


def check(name, good, detail=""):
    results.append(bool(good))
    if not good:
        print("FAIL", name, str(detail)[:300])


class Device:
    """What the firmware does with the sync messages."""

    def __init__(self):
        self.tasks, self.notes, self.id, self.card, self.writes = [], {}, 7, 9, 0

    async def ask(self, message):
        cmd, name = message["cmd"], message.get("name")
        if cmd == "sync":
            return {"cmd": "sync", "id": self.id, "card": self.card, "tasks": [list(t) for t in self.tasks],
                    "notes": [[n, owly.text_hash(t.encode()) if len(t.encode()) <= owly.NOTE_BYTES else None]
                              for n, t in self.notes.items()]}
        if cmd == "md_get":
            return {"cmd": "md", "name": name, "text": self.notes[name]}
        self.writes += 1
        if cmd == "md_put":
            self.notes[name] = message["text"]
        elif cmd == "md_del":
            self.notes.pop(name)
        elif cmd == "tasks_put":
            assert len(message["list"]) <= owly.MAX_TASKS
            assert all(len(t[0].encode()) <= owly.TASK_BYTES for t in message["list"])
            self.tasks = [list(t) for t in message["list"]]
        return {"cmd": "md_ok", "name": name, "ok": True}


def main():
    check("hash matches the firmware", owly.text_hash(b"a") == 0xE40C292C and owly.text_hash(b"") == 2166136261)
    nine = owly.due_stamp("2026-12-21", "09:00")
    check("a due time is wall time", time.gmtime(nine)[:5] == (2026, 12, 21, 9, 0), nine)

    device, state = Device(), {}
    folder = Path(tempfile.mkdtemp(prefix="owly-notes-"))
    sync = lambda: asyncio.run(owly.sync_folder(device.ask, folder, state))
    todo = folder / owly.TASKS_NAME
    note = lambda name: (folder / name).read_text(encoding="utf-8")

    device.tasks = [["Buy milk", 0, nine]]
    device.notes = {"Idea.md": "Idea\nan owl that syncs\n"}
    (folder / "From desk.md").write_text("From desk\ncafé ₹5\n", encoding="utf-8")
    todo.write_text("# Mine\n\nSome words I wrote.\n- [ ] Send the report\n", encoding="utf-8")
    sync()
    check("tasks from both sides meet", [t[0] for t in device.tasks] == ["Send the report", "Buy milk"], device.tasks)
    check("the file keeps my other lines", todo.read_text() ==
          "# Mine\n\nSome words I wrote.\n- [ ] Send the report\n- [ ] Buy milk (@2026-12-21 09:00)\n", todo.read_text())
    check("a note from Owly reaches the folder", note("Idea.md") == "Idea\nan owl that syncs\n")
    check("a note from the folder reaches Owly", device.notes.get("From desk.md") == "From desk\ncafé ₹5\n", device.notes)

    device.writes, before = 0, todo.stat().st_mtime_ns
    check("nothing changed, nothing done", sync() == [] and device.writes == 0 and todo.stat().st_mtime_ns == before)

    device.tasks[1][1] = 1  # ticked on Owly
    todo.write_text(todo.read_text().replace("Send the report", "Send the report (@2026-12-22 17:30)"))
    sync()
    check("a tick on Owly reaches the file", "- [x] Buy milk" in todo.read_text(), todo.read_text())
    check("a time set in the file reaches Owly",
          device.tasks[0] == ["Send the report", 0, owly.due_stamp("2026-12-22", "17:30")], device.tasks)

    device.tasks = [t for t in device.tasks if t[0] != "Buy milk"]
    sync()
    check("deleted on Owly, gone from the file", "Buy milk" not in todo.read_text() and "Some words" in todo.read_text())
    todo.write_text("# Mine\n")
    sync()
    check("deleted in the file, gone from Owly", device.tasks == [], device.tasks)

    long = "Write the quarterly plan for the whole team and send it to everyone before Friday évening"
    todo.write_text(f"- [ ] {long}\n")
    sync(), sync()
    check("a long task is not doubled", len(device.tasks) == 1 and todo.read_text() == f"- [ ] {long}\n",
          (device.tasks, todo.read_text()))
    device.tasks[0][1] = 1
    sync()
    check("ticking it keeps its full text", todo.read_text() == f"- [x] {long}\n", todo.read_text())

    todo.write_text("".join(f"- [ ] task {i}\n" for i in range(40)))
    sync()
    check("only thirty go to Owly, none is lost", len(device.tasks) == 30 and todo.read_text().count("\n") >= 40,
          (len(device.tasks), todo.read_text().count("\n")))

    (folder / "Idea.md").write_text("Idea\nchanged at the desk\n")
    sync()
    check("an edit in the folder reaches Owly", device.notes["Idea.md"] == "Idea\nchanged at the desk\n")
    device.notes["Idea.md"] += "and on Owly\n"
    sync()
    check("an edit on Owly reaches the folder", note("Idea.md").endswith("and on Owly\n"))
    device.notes["Idea.md"] = "Owly's version\n"
    (folder / "Idea.md").write_text("desk version\n")
    sync(), sync()
    check("changed on both, both are kept", note("Idea.md") == "desk version\n" and note("Idea (Owly).md") ==
          "Owly's version\n" and device.notes["Idea.md"] == "desk version\n" and "Idea (Owly).md" in device.notes,
          (note("Idea.md"), device.notes))

    (folder / "From desk.md").unlink()
    sync()
    check("deleted in the folder, deleted on Owly", "From desk.md" not in device.notes, device.notes)
    del device.notes["Idea (Owly).md"]
    sync()
    check("deleted on Owly, moved to .trash", not (folder / "Idea (Owly).md").exists() and
          (folder / ".trash" / "Idea (Owly).md").exists())

    (folder / "Big.md").write_text("x" * 5000)
    sync()
    check("a big note stays on the computer", "Big.md" not in device.notes and note("Big.md") == "x" * 5000)
    device.notes["Small.md"] = "small\n"
    sync()
    (folder / "Small.md").write_text("y" * 5000)
    sync()
    check("a note that grew too big is not deleted anywhere",
          device.notes.get("Small.md") == "small\n" and note("Small.md") == "y" * 5000, device.notes.get("Small.md"))

    device.id, device.card, device.tasks, device.notes = 8, 10, [], {}  # wiped, or a new card
    sync()
    check("a wiped Owly is filled again, nothing is deleted",
          (folder / "Idea.md").exists() and "Idea.md" in device.notes and len(device.tasks) == 30, device.notes)
    for path in folder.glob("*.md"):
        path.unlink()
    sync()
    check("an emptied folder is filled again", (folder / "Idea.md").exists() and "Idea.md" in device.notes and
          len(device.tasks) == 30, (list(folder.iterdir()), len(device.tasks)))
    device.card = 0
    kept = dict(device.notes)
    sync()
    check("without a card the notes are left alone", device.notes == kept)

    print(f"{sum(results)}/{len(results)} passed")
    sys.exit(0 if all(results) else 1)


main()
