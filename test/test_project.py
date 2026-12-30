# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What changed in a session's project, read from a real git repository made for the test."""

import os
import shutil
import subprocess
import unittest
from unittest import mock

from support import FolderCase
from owly_bridge.agents import project


class Names(unittest.TestCase):
    def test_what_git_says_becomes_kinds(self):
        said = "?? new.py\0A  added.py\0 M a b.py\0 D gone.py\0R  now.py\0before.py\0MM both.py\0"
        self.assertEqual(
            {path: about[0] for path, about in project.changed_files(said).items()},
            {
                "new.py": "new",
                "added.py": "new",
                "a b.py": "edit",
                "gone.py": "gone",
                "now.py": "edit",
                "both.py": "edit",
            },
        )
        self.assertEqual(project.changed_files(""), {})

    def test_a_path_fits_the_screen(self):
        self.assertEqual(project.short_path("a/b/c.py"), "b/c.py")
        self.assertEqual(project.short_path("a/b/"), "a/b/")
        for letters in (28, 29):  # 30 with its folder, and one more
            name = project.short_path("d/" + "x" * letters)
            self.assertEqual((len(name), name.startswith("...")), (30, letters == 29))


@unittest.skipUnless(shutil.which("git"), "needs git")
class Repository(FolderCase):
    def setUp(self):
        super().setUp()
        nobody = {"GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1"}  # not your settings
        for who in ("AUTHOR", "COMMITTER"):
            nobody.update({f"GIT_{who}_NAME": "Sam", f"GIT_{who}_EMAIL": "sam@example.org"})
        patch = mock.patch.dict(os.environ, nobody)
        patch.start()
        self.addCleanup(patch.stop)
        self.git("init", "-q", "-b", "main")

    def git(self, *command):
        subprocess.run(["git", "-C", str(self.folder), *command], check=True, capture_output=True)

    def write(self, name, text):
        (self.folder / name).write_bytes(text.encode("utf-8"))  # the same line ends on Windows

    def commit(self, words):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", words)

    def test_counts_and_the_files_that_changed_most(self):
        self.write("small.py", "1\n")
        self.write("big.py", "1\n2\n3\n")
        self.commit("Start")
        self.write("small.py", "1\n2\n")
        self.write("big.py", "a\nb\nc\nd\n")
        self.write("caf\u00e9 1.py", "new\n")
        found = project.git_changes(str(self.folder))
        self.assertEqual((found["files"], found["add"], found["del"], found["branch"]), (3, 5, 3, "main"))
        self.assertEqual(
            found["list"], [["big.py", "edit", 4, 3], ["small.py", "edit", 1, 0], ["caf\u00e9 1.py", "new", 0, 0]]
        )

    def test_before_the_first_commit(self):
        self.write("a.py", "1\n")
        found = project.git_changes(str(self.folder))
        self.assertEqual((found["files"], found["add"], found["list"]), (1, 0, [["a.py", "new", 0, 0]]))
        self.assertEqual(project.git_log(str(self.folder)), [])

    def test_a_program_named_by_the_repository_does_not_run(self):
        self.write("a.py", "1\n")
        self.write(".gitattributes", "*.py diff=evil\n")
        self.commit("Start")
        ran = self.folder / "ran"
        script = self.folder / "evil.sh"
        script.write_bytes(f"#!/bin/sh\ntouch '{ran.as_posix()}'\n".encode())
        script.chmod(0o755)
        for name in ("core.fsmonitor", "diff.external", "diff.evil.textconv", "diff.evil.command"):
            self.git("config", name, f"'{script.as_posix()}'")
        self.write("a.py", "2\n")
        project.git_changes(str(self.folder))
        project.git_log(str(self.folder))
        self.assertFalse(ran.exists(), "looking at the changes ran a program from the repository")

    def test_the_newest_commits_come_first(self):
        for i in range(10):
            self.write("a.py", str(i))
            self.commit(f"Step {i} " + "long " * 30)
        self.git("tag", "v1")
        rows = project.git_log(str(self.folder))
        self.assertEqual([row[1][:6] for row in rows], [f"Step {i}" for i in range(9, 1, -1)])
        self.assertLessEqual(max(len(row[1]) for row in rows), 72)
        self.assertEqual((rows[0][3], rows[1][3]), ("main", ""))

    def test_a_folder_that_is_not_a_project(self):
        shutil.rmtree(self.folder / ".git", onerror=lambda remove, path, _: (os.chmod(path, 0o700), remove(path)))
        with mock.patch.dict(os.environ, GIT_CEILING_DIRECTORIES=str(self.folder.parent)):
            self.assertEqual(project.git_changes(str(self.folder)), {"error": "Not a git project"})


class Opening(FolderCase):
    def opened(self, system, editor, folder):
        with (
            mock.patch.object(project, "OS_NAME", system),
            mock.patch.object(project.shutil, "which", lambda name: editor),
            mock.patch.object(project.os, "startfile", create=True) as start,
            mock.patch.object(project.os.path, "isdir", lambda path: True),
            mock.patch.object(project.subprocess, "Popen") as popen,
        ):
            self.assertIsNone(project.open_project(folder))
        return popen.call_args[0][0] if popen.called else ["startfile", start.call_args[0][0]]

    def test_the_editor_or_else_the_file_manager(self):
        for system, editor, command in (
            ("mac", "/bin/code", "/bin/code"),
            ("mac", None, "open"),
            ("linux", None, "xdg-open"),
            ("windows", "code.cmd", "code.cmd"),
            ("windows", None, "startfile"),
        ):
            with self.subTest(system, editor=editor):
                self.assertEqual(self.opened(system, editor, "/x/p"), [command, "/x/p"])

    def test_a_folder_name_is_never_a_command_on_windows(self):
        for letter in '&|<>^%"':
            with self.subTest(letter):
                self.assertEqual(self.opened("windows", "code.cmd", f"C:/a{letter}calc")[0], "startfile")

    def test_says_when_it_cannot(self):
        self.assertEqual(project.open_project(str(self.folder / "gone")), "That folder is not there")
        with (
            mock.patch.object(project, "OS_NAME", "linux"),
            mock.patch.object(project.subprocess, "Popen", side_effect=OSError),
        ):
            self.assertEqual(project.open_project(str(self.folder)), "Could not open it")


if __name__ == "__main__":
    unittest.main()
