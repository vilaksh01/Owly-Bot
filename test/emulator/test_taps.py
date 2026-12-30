# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A tap sent by a program is always seen, also when Owly is busy as it arrives."""

import re
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.emulator import Emulator


class Taps(unittest.TestCase):
    def words(self, owly):
        """{words: "X Y"} of what is on the screen."""
        lines = owly.say("texts", until="text end")
        return {m[3]: f"{m[1]} {m[2]}" for m in (re.match(r"text (\d+),(\d+) (.*)", line) for line in lines) if m}

    def test_a_tap_that_arrives_at_a_busy_moment(self):
        with Emulator() as owly:
            owly.say("page 0")
            time.sleep(1)
            at = self.words(owly)["Agents"]
            owly.say(f"touch {at}" + "\nshot" * 20)  # all of it is read before the glass is looked at again
            time.sleep(4)
            self.assertIn("Limits", self.words(owly))


if __name__ == "__main__":
    unittest.main()
