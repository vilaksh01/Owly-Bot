# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Settings saved on the card come back as they were, and a file that is not whole changes nothing."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.emulator import Emulator


class Backup(unittest.TestCase):
    def saved(self, owly):
        """What the device's storage holds now, as a backup."""
        self.assertIn("backup: saved", owly.say("backup", until="backup:"))
        return self.file.read_bytes()

    def test_there_and_back(self):
        with Emulator() as owly:
            self.file = Path(owly.card.name) / "owly/settings.owly"
            owly.say("wall 2")
            owly.say("alarm 6 45")
            first = self.saved(owly)
            self.assertIn(b"owlyclock/alarms", first)

            owly.say("wall 4")
            owly.say("alarm 9 30")
            changed = self.saved(owly)
            self.assertNotEqual(changed, first)

            self.file.write_bytes(first[:-9] + b"?" + first[-8:])
            self.assertIn("restore: failed", owly.say("restore", until="restore:"))
            self.assertEqual(self.saved(owly), changed, "a damaged file changed something")

            self.file.write_bytes(first)
            self.assertIn("restore: done, restart now", owly.say("restore", until="restore:"))
            self.assertEqual(self.saved(owly), first)


if __name__ == "__main__":
    unittest.main()
