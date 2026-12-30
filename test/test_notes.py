# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Notes and to-do sync between a folder and a stand-in for the device."""

import asyncio
import time
import unittest

from support import FolderCase
from owly_bridge import notes

NINE = notes.due_stamp("2026-12-21", "09:00")
LONG = "Write the quarterly plan for the whole team and send it to everyone before Friday évening"


class Device:
    """What the firmware does with the sync messages."""

    def __init__(self):
        self.tasks, self.notes, self.id, self.card, self.writes = [], {}, 7, 9, 0

    async def ask(self, message):
        cmd, name = message["cmd"], message.get("name")
        if cmd == "sync":
            return {
                "cmd": "sync",
                "id": self.id,
                "card": self.card,
                "tasks": [list(task) for task in self.tasks],
                "notes": [[name, self.hash_of(text)] for name, text in self.notes.items()],
            }
        if cmd == "md_get":
            return {"cmd": "md", "name": name, "text": self.notes[name]}
        self.writes += 1
        if cmd == "md_put":
            self.notes[name] = message["text"]
        elif cmd == "md_del":
            self.notes.pop(name)
        elif cmd == "tasks_put":
            assert len(message["list"]) <= notes.MAX_TASKS
            assert all(len(task[0].encode()) <= notes.TASK_BYTES for task in message["list"])
            self.tasks = [list(task) for task in message["list"]]
        return {"cmd": "md_ok", "name": name, "ok": True}

    @staticmethod
    def hash_of(text):
        data = text.encode()
        return notes.text_hash(data) if len(data) <= notes.NOTE_BYTES else None


class Sync(FolderCase):
    def setUp(self):
        super().setUp()
        self.device, self.state = Device(), {}

    def sync(self):
        return asyncio.run(notes.sync_folder(self.device.ask, self.folder, self.state))

    def write(self, name, text):
        """Exactly these bytes, whatever this system makes of a line ending."""
        (self.folder / name).write_bytes(text.encode())

    def read(self, name):
        return (self.folder / name).read_bytes().decode()

    def exists(self, name):
        return (self.folder / name).exists()


class Tasks(Sync):
    def test_both_sides_meet_and_other_lines_stay(self):
        self.device.tasks = [["Buy milk", 0, NINE]]
        self.write("To-do.md", "# Mine\n\nSome words I wrote.\n- [ ] Send the report\n")
        self.sync()
        self.assertEqual([task[0] for task in self.device.tasks], ["Send the report", "Buy milk"])
        self.assertEqual(
            self.read("To-do.md"),
            "# Mine\n\nSome words I wrote.\n- [ ] Send the report\n- [ ] Buy milk (@2026-12-21 09:00)\n",
        )

    def test_a_tick_and_a_time_cross(self):
        self.write("To-do.md", "- [ ] Send the report\n- [ ] Buy milk\n")
        self.sync()
        self.device.tasks[1][1] = 1
        self.write("To-do.md", "- [ ] Send the report (@2026-12-22 17:30)\n- [ ] Buy milk\n")
        self.sync()
        self.assertIn("- [x] Buy milk", self.read("To-do.md"))
        self.assertEqual(self.device.tasks[0], ["Send the report", 0, notes.due_stamp("2026-12-22", "17:30")])

    def test_deleted_on_one_side_is_deleted_on_the_other(self):
        self.write("To-do.md", "# Mine\n- [ ] Send the report\n- [ ] Buy milk\n")
        self.sync()
        self.device.tasks.pop()
        self.sync()
        self.assertEqual(self.read("To-do.md"), "# Mine\n- [ ] Send the report\n")
        self.write("To-do.md", "# Mine\n")
        self.sync()
        self.assertEqual(self.device.tasks, [])

    def test_a_long_task_keeps_its_words_and_is_not_doubled(self):
        self.write("To-do.md", f"- [ ] {LONG}\n")
        self.sync()
        self.sync()
        self.assertEqual((len(self.device.tasks), self.read("To-do.md")), (1, f"- [ ] {LONG}\n"))
        self.device.tasks[0][1] = 1
        self.sync()
        self.assertEqual(self.read("To-do.md"), f"- [x] {LONG}\n")

    def test_only_thirty_go_and_none_is_lost(self):
        self.write("To-do.md", "".join(f"- [ ] task {i}\n" for i in range(40)))
        self.sync()
        self.assertEqual(len(self.device.tasks), 30)
        self.assertEqual(self.read("To-do.md").count("- [ ] task"), 40)

    def test_a_due_time_is_wall_time(self):
        self.assertEqual(time.gmtime(NINE)[:5], (2026, 12, 21, 9, 0))


class Notes(Sync):
    def setUp(self):
        super().setUp()
        self.device.notes = {"Idea.md": "Idea\nan owl that syncs\n"}
        self.write("From desk.md", "From desk\ncafé ₹5\n")
        self.sync()

    def test_each_side_gets_the_other_s(self):
        self.assertEqual(self.read("Idea.md"), "Idea\nan owl that syncs\n")
        self.assertEqual(self.device.notes["From desk.md"], "From desk\ncafé ₹5\n")

    def test_nothing_changed_nothing_done(self):
        self.device.writes = 0
        before = {path: path.stat().st_mtime_ns for path in self.folder.iterdir()}
        self.assertEqual(self.sync(), [])
        self.assertEqual(self.device.writes, 0)
        self.assertEqual({path: path.stat().st_mtime_ns for path in self.folder.iterdir()}, before)

    def test_an_edit_reaches_the_other_side(self):
        self.write("Idea.md", "Idea\nchanged at the desk\n")
        self.sync()
        self.assertEqual(self.device.notes["Idea.md"], "Idea\nchanged at the desk\n")
        self.device.notes["Idea.md"] += "and on Owly\n"
        self.sync()
        self.assertEqual(self.read("Idea.md"), "Idea\nchanged at the desk\nand on Owly\n")

    def test_changed_on_both_keeps_both(self):
        self.device.notes["Idea.md"] = "Owly's version\n"
        self.write("Idea.md", "desk version\n")
        self.sync()
        self.sync()
        both = {"Idea.md": "desk version\n", "Idea (Owly).md": "Owly's version\n"}
        self.assertEqual({name: self.read(name) for name in both}, both)
        self.assertEqual({name: self.device.notes[name] for name in both}, both)

    def test_deleted_on_one_side(self):
        (self.folder / "From desk.md").unlink()
        self.sync()
        self.assertNotIn("From desk.md", self.device.notes)
        del self.device.notes["Idea.md"]
        self.sync()
        self.assertFalse(self.exists("Idea.md"))
        self.assertTrue(self.exists(".trash/Idea.md"), "deleted for good, instead of moved")

    def test_a_note_too_big_for_the_device_stays_here(self):
        self.write("Big.md", "x" * 5000)
        self.write("Idea.md", "y" * 5000)  # it was small, and is on both sides
        self.sync()
        self.assertNotIn("Big.md", self.device.notes)
        self.assertEqual(self.device.notes["Idea.md"], "Idea\nan owl that syncs\n")
        self.assertEqual((self.read("Big.md"), self.read("Idea.md")), ("x" * 5000, "y" * 5000))

    def test_the_hash_is_the_firmware_s(self):
        self.assertEqual((notes.text_hash(b"a"), notes.text_hash(b"")), (0xE40C292C, 2166136261))


class Emptied(Sync):
    """A side that has lost everything is filled again. It must never empty the other."""

    def setUp(self):
        super().setUp()
        self.write("Idea.md", "Idea\n")
        self.write("To-do.md", "- [ ] one\n- [ ] two\n")
        self.sync()

    def test_a_wiped_owly(self):
        self.device.id, self.device.card, self.device.tasks, self.device.notes = 8, 10, [], {}
        self.sync()
        self.assertTrue(self.exists("Idea.md"))
        self.assertEqual((len(self.device.tasks), list(self.device.notes)), (2, ["Idea.md"]))

    def test_an_emptied_folder(self):
        for path in self.folder.glob("*.md"):
            path.unlink()
        self.sync()
        self.assertEqual(self.read("Idea.md"), "Idea\n")
        self.assertEqual((len(self.device.tasks), list(self.device.notes)), (2, ["Idea.md"]))

    def test_without_a_card_the_notes_are_left_alone(self):
        self.device.card = 0
        (self.folder / "Idea.md").unlink()
        self.sync()
        self.assertEqual(self.device.notes, {"Idea.md": "Idea\n"})


if __name__ == "__main__":
    unittest.main()
