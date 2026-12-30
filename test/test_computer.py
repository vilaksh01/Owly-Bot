# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What the bridge says of the computer it runs on."""

import asyncio
import unittest
from unittest import mock

from support import DaemonCase, FolderCase
from owly_bridge import computer
from owly_bridge.service import watch

STAT = "cpu  100 20 30 800 50 0 10 0 40 0\ncpu0 1 2 3 4 5 6 7 8 9 0\n"
PMSET = """Now drawing from '{}'
 -InternalBattery-0 (id=1234567)\t{}%; {}; 3:21 remaining present: true
"""


class Reading(unittest.TestCase):
    def test_this_computer_can_be_read(self):
        """On the system the tests run on, whichever it is."""
        here = computer.Computer()
        self.assertIsNone(here.read())  # nothing to compare with yet
        before = computer.ticks()
        while computer.ticks()[1] == before[1]:  # until its counters move
            pass
        reading = here.read()
        self.assertLessEqual({"cpu", "mem"}, set(reading))
        for figure in reading.values():
            self.assertIn(figure, range(101))
        self.assertGreater(reading["mem"], 0)

    def test_how_busy_it_was_is_what_changed(self):
        readings = iter([(100, 1000), (150, 1200), (150, 1200), (400, 1450)])
        with mock.patch.multiple(
            computer, ticks=lambda: next(readings), memory=lambda: 40, battery=mock.Mock(return_value=(80, True))
        ):
            here = computer.Computer()
            self.assertIsNone(here.read())
            self.assertEqual(here.read(), {"cpu": 25, "mem": 40, "bat": 80, "chg": 1})
            self.assertIsNone(here.read())  # no time has passed
            self.assertEqual(here.read()["cpu"], 100)
            computer.battery.assert_called_once()  # it changes slowly, and on a Mac asking starts a program

    def test_nothing_is_made_up(self):
        for missing in ("ticks", "memory"):
            known = {"ticks": lambda: (1, 2), "memory": lambda: 40, "battery": lambda: None, missing: lambda: None}
            with mock.patch.multiple(computer, **known):
                here = computer.Computer()
                here.read()
                self.assertIsNone(here.read())


class Linux(FolderCase):
    def test_processor(self):
        self.assertEqual(computer.linux_ticks(STAT), (160, 1010))  # neither idle, nor waiting for a disk, nor guests
        self.assertIsNone(computer.linux_ticks(""))

    def test_memory(self):
        self.assertEqual(computer.linux_memory("MemTotal:  1000 kB\nMemFree:  10 kB\nMemAvailable:  600 kB\n"), 40)
        self.assertIsNone(computer.linux_memory("MemTotal:  1000 kB\nMemFree:  10 kB\n"))  # before Linux 3.14

    def supply(self, name, **says):
        (self.folder / name).mkdir()
        for what, text in says.items():
            (self.folder / name / what).write_text(text + "\n")

    def test_battery(self):
        self.supply("AC", type="Mains", online="1")
        self.supply("A-mouse", type="Battery", scope="Device", capacity="5", status="Discharging")
        self.assertIsNone(computer.linux_battery(self.folder))
        self.supply("BAT0", type="Battery", capacity="77", status="Discharging")
        self.assertEqual(computer.linux_battery(self.folder), (77, False))
        (self.folder / "BAT0/status").write_text("Charging\n")
        self.assertEqual(computer.linux_battery(self.folder), (77, True))
        self.assertIsNone(computer.linux_battery(self.folder / "nowhere"))


class Mac(unittest.TestCase):
    def test_battery(self):
        self.assertEqual(computer.mac_battery(PMSET.format("AC Power", 100, "charged")), (100, True))
        self.assertEqual(computer.mac_battery(PMSET.format("Battery Power", 9, "discharging")), (9, False))
        self.assertIsNone(computer.mac_battery("Now drawing from 'AC Power'\n"))  # one without a battery


class Telling(DaemonCase):
    async def told(self, *readings):
        """What is sent while the computer gives these readings, one each time it is asked."""
        given = mock.Mock(side_effect=[*readings, asyncio.CancelledError])
        with (
            mock.patch.object(watch.Computer, "read", given),
            mock.patch.object(watch, "COMPUTER_EVERY", 0),
            self.assertRaises(asyncio.CancelledError),
        ):
            await watch.computer(self.daemon)
        return [message for message in self.wire if message["cmd"] == "pc"]

    async def test_every_reading_is_sent(self):
        reading = {"cpu": 12, "mem": 40}
        self.assertEqual(
            await self.told(None, reading, reading), [{"cmd": "pc", "host": watch.HOST, "cpu": 12, "mem": 40}] * 2
        )

    async def test_a_system_that_will_not_say(self):
        with (
            mock.patch.object(watch.Computer, "read", side_effect=OSError),
            mock.patch.object(watch, "print", create=True),
        ):
            await asyncio.wait_for(watch.computer(self.daemon), 5)
        self.assertEqual(self.wire, [])


if __name__ == "__main__":
    unittest.main()
