# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The tools: a check that lets everything through is worse than none, so each is shown something wrong."""

import importlib.util
import shutil
import sys
import unittest
from pathlib import Path
from unittest import mock

import support

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import check
import lang_table
import make_fonts
import untranslated

from tools import device, emulator, record


class ToolCase(support.FolderCase):
    def write(self, name, text):
        path = self.folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return name


class Checks(ToolCase):
    def setUp(self):
        super().setUp()
        for name, value in (("ROOT", self.folder), ("SRC", self.folder / "firmware/src")):
            patch = mock.patch.object(check, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def of(self, *names):
        return mock.patch.object(check, "ours", lambda: list(names))

    def test_an_include_from_a_layer_above(self):
        self.write("firmware/src/core/a.cpp", '#include "core/b.h"\n#include "ui/kit.h"\n')
        self.write("firmware/src/apps/c.cpp", '#include "ui/kit.h"\n')
        self.assertEqual(check.layers(), ["core/a.cpp may not include ui/kit.h"])

    def test_a_call_to_a_layer_above(self):
        listing = (
            "core/a.cpp.o:         U draw()\ncore/a.cpp.o:00000000 T count()\ncore/a.cpp.o:         U malloc\n"
            "ui/b.cpp.o:00000010 T draw()\nui/b.cpp.o:         U count()\nui/b.cpp.o:00000004 t hidden()\n"
        )
        made, used = check.symbols(listing)
        self.assertEqual(made, {"count()": "core/a.cpp", "draw()": "ui/b.cpp"})
        self.assertEqual(check.upwards(made, used), ["core/a.cpp may not use draw(), which is in ui/b.cpp"])

    def test_the_board_named_outside_hal(self):
        self.write("firmware/src/hal/a.cpp", "M5.begin();\n")
        self.write("firmware/src/ui/b.cpp", "// M5.begin() is in hal/\nint x;\npinMode(3, OUTPUT);\n")
        self.assertEqual(check.hardware(), ["firmware/src/ui/b.cpp:3 uses pinMode: ask hal/ for it"])

    def test_a_key(self):
        names = self.write("a.txt", "AKIA" + "A" * 16), self.write("b.txt", "nothing to hide")
        with self.of(*names):
            self.assertEqual(check.secrets(), ["looks like a key or token: a.txt"])

    def test_a_file_without_its_licence(self):
        lines = "SPDX-License-Identifier: Apache-2.0", "SPDX-FileCopyrightText: 2026 Somebody"
        good = self.write("a.py", "".join(f"# {line}\n" for line in lines))
        with self.of(good, self.write("b.cpp", "".join(f"# {line}\n" for line in lines)), "gone.md"):
            self.assertEqual(len(check.headers()), 2, "both lines are missing: # does not start a comment in C++")

    def test_a_link_to_nothing(self):
        text = '[a](b.md) [c](#part) [d](https://example.org) [e](sub/) `[f](in-code.md)` <img src="lost.png">\n'
        self.write("sub/b.md", "")
        with self.of(self.write("a.md", text)):
            self.assertEqual(check.doc_links(), ["a.md: b.md", "a.md: lost.png"])

    def test_a_program_that_fails(self):
        self.assertEqual(check.run(sys.executable, "-c", "print('fine')"), [])
        self.assertEqual(check.run(sys.executable, "-c", "print('why'); raise SystemExit(3)"), ["why"])
        self.assertEqual(check.run(sys.executable, "-c", "raise SystemExit(3)"), [f"{sys.executable} ended with 3"])


class Words(unittest.TestCase):
    def test_a_translation_that_is_missing(self):
        row = '    {"Say \\"hi\\"", {%s}},\n'
        words = lang_table.table(row % ", ".join(f'"{lang}"' for lang in lang_table.LANGS))
        self.assertEqual(words, {'Say \\"hi\\"': {lang: lang for lang in lang_table.LANGS}})
        with self.assertRaisesRegex(ValueError, "has 2 translations, not 9"):
            lang_table.table(row % '"a", "b"')

    def test_letters_that_have_no_picture(self):
        with mock.patch.object(check, "text_of", lambda _: "zh \nja \nko \n"):
            self.assertGreater(len(check.fonts()), 100)
        self.assertEqual(check.fonts(), [])

    def test_the_words_in_code(self):
        code = 'say("Hello");  // "not this"\n/* "nor\nthis" */ char c = \'"\'; say("a \\"b\\"");'
        self.assertEqual(untranslated.strings(code), ["Hello", 'a \\"b\\"'])

    def test_everyday_korean(self):
        letters = make_fonts.korean_everyday()
        self.assertEqual((len(letters), letters[0], letters[-1]), (2350, "가", "힝"))


class Port:
    """A serial port with an Owly behind it that has this to say."""

    in_waiting, timeout, rts = 0, 0.3, False

    def __init__(self, *lines, picture=b""):
        self.lines, self.picture, self.written, self.closed = list(lines), picture, [], False

    def readline(self):
        return self.lines.pop(0) if self.lines else b""

    def read(self, size):
        return self.picture[:size]

    def write(self, data):
        self.written.append(data)

    def reset_input_buffer(self):
        pass

    def close(self):
        self.closed = True


class OnTheCable(unittest.TestCase):
    def owly(self, *lines, picture=b""):
        found = device.Device.__new__(device.Device)
        found.port, found.faults = Port(*lines, picture=picture), []
        return found

    def test_what_is_on_the_screen(self):
        lines = b"text 10,20 Home\n", b"ui: page 0 took 12 ms\n", b"text -4,30 Agents, 2\n", b"text end\n"
        self.assertEqual(self.owly(*lines).texts(), [(10, 20, "Home"), (-4, 30, "Agents, 2")])
        self.assertEqual(self.owly(*lines).find("Agents", exact=False), (-4, 30))
        self.assertIsNone(self.owly(*lines).find("Agents"))

    def test_a_crash_is_kept(self):
        owly = self.owly(b"Guru Meditation Error\n")
        owly.line()
        self.assertEqual(owly.faults, ["Guru Meditation Error"])

    def test_a_picture_that_was_cut_short(self):
        self.assertEqual(self.owly(b"SHOT 4\n", picture=b"abcd").frame(), b"abcd")
        with self.assertRaisesRegex(TimeoutError, "after 3 of 4 bytes"):
            self.owly(b"SHOT 4\n", picture=b"abc").frame()

    def test_your_own_screen_comes_back_after_a_failure(self):
        owly = self.owly()
        owly.start, owly.restart = mock.Mock(), mock.Mock()
        with self.assertRaises(KeyError), owly:
            raise KeyError
        owly.restart.assert_called_once()
        self.assertTrue(owly.port.closed)

    def test_a_cable_that_was_taken_out(self):
        owly = self.owly()
        owly.start, owly.restart = mock.Mock(), mock.Mock(side_effect=OSError("Device not configured"))
        with self.assertRaisesRegex(OSError, "read failed"), owly:
            raise OSError("read failed")
        self.assertTrue(owly.port.closed)


class Recorded(unittest.TestCase):
    def results(self, free=(84000, 84000), faults=(), stack=1408, **more):
        seen = record.Seen(list(free), [70000] * len(free), {"loopTask": 3272, "nimble_host": stack}, rounds=len(free))
        for name, value in more.items():
            setattr(seen, name, value)
        return {result.what: result.passed for result in record.judged(seen, list(faults), 3600)}

    def test_what_the_device_prints(self):
        said = ["saver: off", "mem: internal 83988 free, 73716 largest, psram 3421459 free"]
        self.assertEqual(record.memory(said), (83988, 73716))
        self.assertIsNone(record.memory(["saver: off"]))
        table = [
            "task         prio core stack left",
            "loopTask        1    1     3272 B",
            "ipc0            1    0      432 B",
        ]
        self.assertEqual(record.stacks(table), {"loopTask": 3272, "ipc0": 432})

    def test_what_fails_a_release(self):
        self.assertEqual(set(self.results().values()), {True})
        leak = [90000 - i * 700 for i in range(12)]
        self.assertFalse(self.results(free=leak)["Memory"])
        self.assertTrue(
            self.results(free=[84000, 60000, 84000, 84000])["Memory"], "a dip that is given back is no leak"
        )
        self.assertFalse(self.results(rounds=3)["Memory"], "a round that did not answer")
        self.assertFalse(self.results(faults=["rst:0xc (SW_CPU_RESET)"])["Use"])
        self.assertFalse(self.results(stack=200)["Stacks"])
        self.assertFalse(self.results(stacks={"loopTask": 900})["Stacks"], "our own tasks need more")
        self.assertFalse(self.results(unlinked=1)["Connection"])

    def test_a_start(self):
        lines = b"rst:0x1 (POWERON_RESET)\n", b"boot: power on \n", b"boot: slot app0, version 1.1.0\n"
        lines += b"Community build 84bac2e9\n", b"Owly 3A7F ready\n", b"mem: internal 9 free, 8 largest, psram 7 free\n"
        owly = device.Device.__new__(device.Device)
        owly.port, owly.faults = Port(*lines), []
        why, answered, build = record.restarted(owly)
        self.assertEqual((why, build, owly.faults), ("power on", "Community build 84bac2e9", []))
        self.assertIsNotNone(answered)

    def test_a_failure_is_written_down(self):
        text = record.page("1.1.0", "b", "2026-12-31", "Linux", [record.Result("Use", False, "Guru")])
        self.assertIn("| Use | **failed** | Guru |", text)


class Emulated(unittest.TestCase):
    @unittest.skipUnless(shutil.which("false"), "needs a program that ends at once")
    def test_a_program_that_does_not_start(self):
        with mock.patch.object(emulator, "PROGRAM", Path(shutil.which("false"))):
            owly = emulator.Emulator()
            with self.assertRaisesRegex(RuntimeError, "did not start"), owly:
                pass
        self.assertFalse(Path(owly.card.name).exists(), "its card is not left behind")


@unittest.skipUnless(importlib.util.find_spec("lupa"), "needs lupa")
class Simulated(ToolCase):
    def problem(self, text):
        import simulate

        return simulate.problem_with(self.folder / self.write("a.lua", text), 5)

    def test_apps_that_are_fine(self):
        for text in ("owly.cls()", "while true do owly.flip() end", "while true do owly.wait(50) end"):
            with self.subTest(text):
                self.assertEqual(self.problem(text), "")

    def test_what_is_wrong_and_where(self):
        self.assertIn("a.lua:2:", self.problem("owly.cls()\nowly.nothing()"))
        self.assertIn("a.lua:1:", self.problem("while"))

    def test_the_computer_is_out_of_reach(self):
        for name in ("os", "io", "require", "load", "debug", "python"):
            with self.subTest(name):
                self.assertEqual(self.problem(f"assert({name} == nil)"), "")
        self.assertIn("not allowed", self.problem("local x = owly.cls.__globals__"))


if __name__ == "__main__":
    unittest.main()
