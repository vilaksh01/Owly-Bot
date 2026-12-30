# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The steps a session took, as the device lists them, and the questions it asks."""

import json
import unittest

import support  # noqa: F401
from owly_bridge.agents.flow import add_step, flow_list, flow_step
from owly_bridge.agents.project import git_log
from owly_bridge.agents.questions import answered, question_for_device
from owly_bridge.service.wire import MAX_LINE, fitted, wire_line
from owly_bridge.text import ago, one_line

QUESTION = {
    "questions": [{"question": "Which colour?", "header": "C", "options": [{"label": "Red"}, {"label": "Blue"}]}]
}


class Steps(unittest.TestCase):
    def test_like_steps_are_told_together(self):
        steps = []
        for kind, name in (
            ("ask", "Fix it"),
            ("read", "a.py"),
            ("read", "b.py"),
            ("read", "a.py"),
            ("edit", "a.py"),
            ("edit", "a.py"),
            ("run", "Run the tests"),
            ("done", "All good"),
        ):
            add_step(steps, kind, name, now=1000)
        told = flow_list(steps, {"src/a.py": (3, 1)}, now=1130)
        self.assertEqual(
            [step[1] for step in told], ["Finished", "Run the tests", "Edited a.py", "Read 2 files", "Prompt"]
        )
        self.assertEqual((told[2][2], told[3][2], told[0][3]), ("2 times \u00b7 +3 -1", "a.py, b.py", "2m"))

    def test_a_long_session_stays_small(self):
        steps = []
        for i in range(200):
            add_step(steps, "edit", f"{'x' * 50}{i}.py")
        self.assertEqual(len(steps), 60)
        self.assertLess(len(json.dumps(flow_list(steps))), 2500)

    def test_only_the_newest_words_are_kept_whole(self):
        steps = []
        for i in range(14):
            add_step(steps, "say", "word " * 60 + str(i))
        told = flow_list(steps)
        self.assertEqual(len(told[0][2]), 200)
        self.assertLessEqual(len(told[1][2]), 60)
        self.assertLess(len(json.dumps(told)), 3000)

    def test_a_step_is_named_by_its_file(self):
        self.assertIsNone(flow_step("TodoWrite", {}))
        self.assertEqual(flow_step("Read", {"file_path": "/p/a.py"}), ["read", "a.py"])

    def test_a_folder_that_is_not_there_has_no_commits(self):
        self.assertEqual(git_log("/nonexistent"), [])


class Question(unittest.TestCase):
    def test_one_question_with_choices_goes_to_the_device(self):
        self.assertEqual(question_for_device(QUESTION), ("Which colour?", ["Red", "Blue"]))
        self.assertIsNone(question_for_device({"questions": QUESTION["questions"] * 2}))
        self.assertIsNone(question_for_device({}))

    def test_the_answer_goes_back_with_the_question(self):
        out = answered(QUESTION, "Which colour?", "Blue")["hookSpecificOutput"]["updatedInput"]
        self.assertEqual(out, {**QUESTION, "answers": {"Which colour?": "Blue"}})


class Text(unittest.TestCase):
    def test_markdown_becomes_one_plain_line(self):
        self.assertEqual(one_line("## Done\n- fixed `a.py`, see [this](http://x)", 80), "Done fixed a.py , see this")

    def test_how_long_ago(self):
        self.assertEqual((ago(5), ago(7200)), ("now", "2h"))

    def test_an_answer_in_a_wide_script_fits_one_line(self):
        big = {
            "cmd": "changes",
            "sid": "x",
            "flow": [["say", "क" * 40, "क" * 200, "1m"]] * 14,
            "log": [["a1b2c3d", "中" * 72, "1d", ""]] * 8,
            "list": [["नाम" * 6, "edit", 1, 1]] * 8,
        }
        small = fitted(big)
        self.assertLessEqual(len(wire_line(small)), MAX_LINE)
        self.assertTrue(small["flow"])
        self.assertEqual(len(big["flow"]), 14, "the original was changed")
        self.assertEqual(json.loads(wire_line({"a": "क"})), {"a": "क"})


if __name__ == "__main__":
    unittest.main()
