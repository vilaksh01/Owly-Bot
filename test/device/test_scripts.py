# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The script manager on the device, pressed over USB: create, edit, run, undo, rename, delete.

    python3 -m unittest discover -s test/device -p test_scripts.py

Needs an Owly on USB with a card in it, and pyserial. It makes a script called "hi", then removes it.
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.device import Device

SCRIPTS = 12  # the page
# Where things are: the name keyboard has four rows and the code keyboard five.
KEY_H, KEY_I, KEY_OK = (195, 118), (240, 70), (295, 214)
PAREN, CODE_OK = (19, 66), (295, 220)
DONE = (160, 215)
STOP = "\uf04d  Stop"  # what a running script shows
LOOP = "for i = 1, 5 do"


class Scripts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.owly = Device()
        cls.addClassCleanup(cls.owly.close)
        cls.owly.start()

    def setUp(self):
        self.remove("hi")
        self.remove("hii")
        self.owly.tap("New script", exact=False, wait=1.5)
        for key in (KEY_H, KEY_I):
            self.owly.touch(*key)
        self.owly.touch(*KEY_OK, 2)
        self.assertIn("-- hi", self.code(), "the new script is not open, so nothing further is pressed")
        self.addCleanup(self.owly.page, 0)
        self.addCleanup(self.owly.say, "tap 0")  # back: a keyboard left open would take the next test's touches

    def tearDown(self):
        self.assertEqual(self.owly.faults, [])

    def remove(self, name):
        self.owly.page(SCRIPTS)
        if self.owly.find(name):
            self.owly.tap(name)
            self.more("Delete script", wait=0.8)
            self.owly.tap("Tap again", wait=2)

    def more(self, key, wait=1.5):
        self.owly.tap("More")
        self.owly.tap(key, wait=wait)

    def add(self, line):
        self.owly.tap("Add")
        self.owly.tap(line, wait=1.5)

    def code(self):
        """The rows of the program that are in view, top to bottom, without their numbers."""
        rows = sorted(self.owly.texts(), key=lambda row: row[1])
        return [words for _, y, words in rows if 50 < y < 190 and not words.isdigit()]

    def typing(self, line):
        """Whether the keyboard is open on this line, which it shows at the top."""
        return any(words == line and y < 30 for _, y, words in self.owly.texts())

    def check_layout(self):
        # Long lines of code end in "..." until they are selected.
        self.assertEqual([line for line in self.owly.audit() if not line.startswith("audit short")], [])

    def test_a_new_script_runs(self):
        self.assertIn('print("Hello")', self.code())
        for tool in ("Edit", "Add", "Delete", "More", "Run"):
            self.assertTrue(self.owly.find(tool), tool)
        self.check_layout()
        self.owly.tap("Run", wait=2)
        self.assertTrue(self.owly.shows("Hello", "Finished"))
        self.check_layout()
        self.owly.touch(*DONE, 1.2)
        self.assertTrue(self.owly.find("Run"), "Done returns to the editor")

    def test_ready_lines_go_where_they_belong(self):
        self.owly.tap("Add")
        self.assertTrue(self.owly.shows("Type a line", "Beep", "Repeat"))
        self.check_layout()
        self.owly.tap("Repeat", wait=1.5)
        self.add("Print")
        self.assertEqual(self.code()[-3:], [LOOP, 'print("Hello")', "end"], "the next line goes inside the loop")
        self.add("Beep")
        code = self.code()
        self.assertEqual(code[code.index(LOOP) + 1 :][:2], ['print("Hello")', "owly.tone(880, 200)"], "below the last")

    def test_a_mistake_is_reported_and_undone(self):
        self.add("Repeat")
        self.owly.tap('print("Hello")')
        self.owly.tap(LOOP)
        self.assertFalse(self.typing(LOOP), "the first tap only selects")
        self.owly.tap(LOOP, wait=1.5)
        self.assertTrue(self.typing(LOOP), "tapping the selected line opens it to type")
        self.owly.touch(*PAREN)
        self.owly.touch(*CODE_OK, 2)
        self.assertTrue(self.owly.shows("Line "), "the mistake is reported with its line")
        self.check_layout()
        self.more("Undo")
        self.assertFalse(self.owly.shows("Line "))
        self.assertIn(LOOP, self.code())

    def test_lines_can_be_copied_and_deleted(self):
        self.owly.tap("More")
        for key in ("Undo", "Copy line", "Move up", "Move down", "Rename", "Delete script"):
            self.assertTrue(self.owly.find(key), key)
        self.check_layout()
        self.owly.tap("Copy line", wait=1.5)
        copied = self.code()
        self.assertEqual(len(copied), len(set(copied)) + 1)
        self.owly.tap("Delete", wait=1.5)
        self.assertEqual(len(self.code()), len(copied) - 1)
        self.more("Undo")
        self.assertEqual(self.code(), copied)

    def test_rename_run_from_the_circle_and_delete(self):
        self.more("Rename")
        self.owly.touch(*KEY_I)
        self.owly.touch(*KEY_OK, 2)
        self.assertTrue(self.owly.find("hii") and self.owly.find("Run"))
        self.owly.say("tap 2", 2)  # the right circle
        self.assertTrue(self.owly.shows("Done") or self.owly.shows(STOP))
        self.owly.touch(*DONE, 1.2)
        self.owly.say("tap 0", 1.2)  # back
        self.assertTrue(self.owly.find("hii"))
        self.owly.tap("hii")
        self.more("Delete script", wait=0.8)
        self.assertTrue(self.owly.find("Tap again"), "delete asks twice")
        self.owly.tap("Tap again", wait=2)
        self.assertFalse(self.owly.find("hii"))


if __name__ == "__main__":
    unittest.main()
