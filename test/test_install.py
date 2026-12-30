# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Owly's hooks in an agent's settings: added beside yours, reported by the doctor."""

import argparse
import contextlib
import io
import json
import unittest
from unittest import mock

from support import BRIDGE, FolderCase
from owly_bridge.agents import install


class Versions(unittest.TestCase):
    def test_newer_events_only_where_they_are_known(self):
        for version, events in (
            ((2, 1, 143), install.CLAUDE_EVENTS + install.CLAUDE_NEWER),
            ((2, 0, 9), install.CLAUDE_EVENTS),
            (None, install.CLAUDE_EVENTS),
        ):
            with self.subTest(version), mock.patch.object(install, "claude_version", lambda version=version: version):
                self.assertEqual(install.claude_events(), events)


class Settings(FolderCase):
    def setUp(self):
        super().setUp()
        patch = mock.patch.object(install, "claude_version", lambda: None)
        patch.start()
        self.addCleanup(patch.stop)
        self.path = self.folder / "settings.json"

    def install(self, uninstall=False):
        args = argparse.Namespace(agent="claude", account="work", wait=30, uninstall=uninstall, config_dir=None)
        with contextlib.redirect_stdout(io.StringIO()):
            install.install_into(args, self.path, install.CLAUDE_EVENTS)
        return json.loads(self.path.read_text())

    def test_nothing_installed(self):
        self.assertEqual(install.hook_report(self.folder), ([], install.CLAUDE_EVENTS, []))

    def test_every_event_runs_this_program(self):
        settings = self.install()
        have, missing, gone = install.hook_report(self.folder)
        self.assertEqual((sorted(have), missing, gone), (sorted(install.CLAUDE_EVENTS), [], []))
        self.assertIn(str(BRIDGE / "owly.py"), json.dumps(settings["hooks"]["Stop"]).replace("\\\\", "\\"))

    def test_yours_stay_yours(self):
        yours = {"hooks": [{"type": "command", "command": "echo mine"}]}
        self.path.write_text(json.dumps({"model": "opus", "hooks": {"Stop": [yours]}}))
        self.assertIn(yours, self.install()["hooks"]["Stop"])
        self.assertIn(yours, self.install()["hooks"]["Stop"], "installed twice")
        self.assertEqual(self.install(uninstall=True), {"model": "opus", "hooks": {"Stop": [yours]}})

    def test_a_program_that_has_moved_is_reported(self):
        settings = self.install()
        settings["hooks"]["Stop"][0]["hooks"][0]["args"][0] = "/nonexistent/owly.py"
        self.path.write_text(json.dumps(settings))
        self.assertEqual(install.hook_report(self.folder)[2], ["/nonexistent/owly.py"])


if __name__ == "__main__":
    unittest.main()
