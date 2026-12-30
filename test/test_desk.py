# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Music controls and the deck's keys: the commands that would be run. Nothing is pressed or played."""

import asyncio
import datetime
import enum
import json
import os
import sys
import types
import unittest
from unittest import mock

from support import DaemonCase, FolderCase
from owly_bridge.desk import actions, keys, media
from owly_bridge.service import watch


def installed(*programs):
    """Only these are on the PATH."""
    return mock.patch("shutil.which", lambda name: "/bin/" + name if name in programs else None)


class Media(unittest.IsolatedAsyncioTestCase):
    @installed("playerctl")
    @mock.patch.object(media, "OS_NAME", "linux")
    async def test_linux(self):
        self.assertEqual(media.seek_command(61.5), ["playerctl", "position", "61.5"])
        for what, track, last in (
            ("repeat", {}, ["loop", "Playlist"]),  # off, then all, then one
            ("repeat", {"rep": 2}, ["loop", "Track"]),
            ("repeat", {"rep": 1}, ["loop", "None"]),
            ("shuffle", {"shuf": 0}, ["shuffle", "On"]),
            ("shuffle", {"shuf": 1}, ["shuffle", "Off"]),
        ):
            with self.subTest(what, **track):
                self.assertEqual(media.mode_command(what, track), ["playerctl", *last])

    @installed("media-control")
    @mock.patch.object(media, "OS_NAME", "mac")
    @mock.patch.object(media, "output", lambda command, timeout=3: "")
    async def test_mac_with_media_control(self):
        self.assertEqual(media.seek_command(90), ["media-control", "seek", "90"])
        self.assertEqual(media.mode_command("repeat", {"rep": 2}), ["media-control", "repeat", "track"])
        self.assertEqual(media.mode_command("shuffle", {"shuf": 1}), ["media-control", "shuffle", "off"])

    @installed()
    @mock.patch.object(media, "OS_NAME", "mac")
    @mock.patch.object(media, "output", lambda command, timeout=3: "")
    async def test_mac_alone(self):
        self.assertEqual(
            media.mode_command("repeat", {"app": "Music", "rep": 0}),
            ["osascript", "-e", 'tell application "Music" to set song repeat to all'],
        )
        self.assertEqual(
            media.mode_command("shuffle", {"app": "Spotify", "shuf": 0}),
            ["osascript", "-e", 'tell application "Spotify" to set shuffling to true'],
        )
        self.assertIsNone(media.seek_command(5), "no player is open")
        self.assertIsNone(media.mode_command("repeat", {"app": "Safari"}))

    @installed()
    @mock.patch.object(media, "OS_NAME", "linux")
    async def test_nothing_to_ask_does_nothing(self):
        self.assertIsNone(media.seek_command(5))
        self.assertIsNone(media.mode_command("shuffle", {}))

    @installed("playerctl")
    @mock.patch.object(media, "OS_NAME", "linux")
    async def test_only_a_sensible_position_reaches_the_player(self):
        ran = []
        with mock.patch.object(media, "output", lambda command, timeout=3: ran.append(command) or ""):
            for bad in ("5", None, -3, float("nan"), 10**9, "x"):
                await media.seek(bad)
            self.assertEqual(ran, [])
            await media.seek(12.34)
        self.assertEqual(ran, [["playerctl", "position", "12.3"]])


class Repeat(enum.IntEnum):
    NONE, TRACK, LIST = range(3)


class WindowsMedia(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.session = mock.Mock(source_app_user_model_id="Spotify.exe")
        self.info = self.session.get_playback_info.return_value
        self.info.playback_status, self.info.auto_repeat_mode, self.info.is_shuffle_active = 4, Repeat.LIST, True
        self.session.try_get_media_properties_async = mock.AsyncMock(
            return_value=types.SimpleNamespace(title="A song", artist="A band")
        )
        for name in ("auto_repeat_mode", "shuffle_active", "playback_position"):
            setattr(self.session, f"try_change_{name}_async", mock.AsyncMock())
        timeline = self.session.get_timeline_properties.return_value
        timeline.end_time, timeline.position = datetime.timedelta(minutes=3), datetime.timedelta(seconds=5)
        for change in (
            mock.patch.object(media, "OS_NAME", "windows"),
            mock.patch.object(media, "windows_session", mock.AsyncMock(return_value=self.session)),
        ):
            change.start()
            self.addCleanup(change.stop)

    async def test_what_is_playing(self):
        track = {"title": "A song", "artist": "A band", "app": "Spotify", "playing": True, "dur": 180, "pos": 5}
        self.assertEqual(await media.now_playing(), {**track, "rep": 2, "shuf": 1})
        self.info.is_shuffle_active = types.SimpleNamespace(value=False)  # as the older package says it
        self.assertEqual((await media.now_playing())["shuf"], 0)

    async def test_moving_it(self):
        self.assertEqual(await media.advance("repeat"), "")
        self.session.try_change_auto_repeat_mode_async.assert_awaited_with(Repeat.TRACK)
        self.assertEqual(await media.advance("shuffle"), "")
        self.session.try_change_shuffle_active_async.assert_awaited_with(False)
        await media.seek(2)
        self.session.try_change_playback_position_async.assert_awaited_with(20_000_000)

    async def test_a_player_without_repeat(self):
        self.info.auto_repeat_mode = None
        self.assertEqual(await media.advance("repeat"), "This player cannot")

    async def test_without_the_package(self):
        media.windows_session.side_effect = ImportError
        self.assertIsNone(await media.now_playing())


class Keys(unittest.TestCase):
    def pressed(self, system, *specs):
        ran = []
        with mock.patch.object(keys, "OS_NAME", system), mock.patch.object(keys, "checked", ran.append):
            for spec in specs:
                keys.press(spec)
        return ran

    def test_mac(self):
        said = [command[2] for command in self.pressed("mac", "ctrl+`", "mod+/", "mod+shift+p")]
        self.assertEqual(
            said,
            [
                'tell application "System Events" to key code 50 using {control down}',
                'tell application "System Events" to key code 44 using {command down}',
                'tell application "System Events" to keystroke "p" using {command down, shift down}',
            ],
        )

    @mock.patch.dict(os.environ)
    def test_linux(self):
        os.environ.pop("WAYLAND_DISPLAY", None)
        with installed("xdotool"):
            self.assertEqual(
                self.pressed("linux", "ctrl+`", "mod+/"),
                [
                    ["xdotool", "key", "--clearmodifiers", "ctrl+grave"],
                    ["xdotool", "key", "--clearmodifiers", "ctrl+slash"],
                ],
            )
        with installed("ydotool"):
            self.assertEqual(self.pressed("linux", "ctrl+`"), [["ydotool", "key", "29:1", "41:1", "41:0", "29:0"]])

    def test_every_starter_key_has_a_code(self):
        for action in actions.starter_actions():
            given = action.get("keys") or []
            for spec in given if isinstance(given, list) else [given]:
                last = keys.keys_of(spec)[-1]
                for codes in (keys.MAC_CODES, keys.EVDEV):
                    self.assertTrue(len(last) > 1 or last.isalnum() or last in codes, spec)

    def test_says_when_the_mac_does_not_allow_keys(self):
        with (
            mock.patch.object(actions, "keys_allowed", lambda: False),
            mock.patch.object(keys, "OS_NAME", "mac"),
            mock.patch.object(actions, "OS_NAME", "mac"),
            mock.patch.object(actions, "press") as press,
        ):
            self.assertIn("Accessibility", actions.send_keys({"keys": "enter"}))
        press.assert_not_called()


class AppAwareKeys(unittest.TestCase):
    """New chat is one key in an editor, another in a browser, and a word in a terminal."""

    def sent_to(self, front, action):
        sent = []
        with mock.patch.multiple(
            actions,
            keys_allowed=lambda: True,
            foreground_app=lambda: front,
            press=lambda spec: sent.append(("keys", spec)),
            type_text=lambda text: sent.append(("type", text)),
        ):
            self.assertEqual(actions.send_keys(action), "")
        return sent

    def test_the_app_in_front_decides(self):
        action = next(a for a in actions.starter_actions() if a["label"] == "New chat")
        editor, terminal, other = ("keys", "mod+shift+esc"), ("type", "/clear"), ("keys", "mod+shift+o")
        for front, want in (
            ("Code", editor),
            ("main.py - owly - Visual Studio Code", editor),
            ("Cursor", editor),
            ("Terminal", terminal),
            ("iTerm2", terminal),
            ("Windows PowerShell", terminal),
            ("Google Chrome", other),
            ("Claude", other),
            ("Xcode", other),
            ("", other),
        ):
            with self.subTest(front):
                self.assertEqual(self.sent_to(front, action), [want])

    def test_a_bad_pattern_is_skipped(self):
        self.assertEqual(self.sent_to("Code", {"keys": "a", "when": [{"app": "(", "keys": "b"}]}), [("keys", "a")])

    def test_only_the_untouched_starter_is_upgraded(self):
        old = {"label": "New chat", "icon": "new", "keys": "mod+shift+o"}
        yours = {**old, "keys": "mod+n"}
        self.assertEqual(actions.upgraded([dict(old), yours]), [{**old, **actions.NEW_CHAT}, yours])
        self.assertEqual([a["label"] for a in actions.starter_actions() if "when" in a], ["New chat"])


class YourActions(FolderCase):
    """What the device may start on this computer: only what you wrote down."""

    def setUp(self):
        super().setUp()
        patch = mock.patch.object(actions, "ACTIONS_FILE", self.folder / "new" / "actions.json")
        patch.start()
        self.addCleanup(patch.stop)

    def test_the_first_time_there_is_a_starter(self):
        self.assertEqual(actions.load_actions(), actions.starter_actions())
        self.assertTrue(actions.ACTIONS_FILE.exists())

    def test_unusable_entries_are_left_out(self):
        good = {"label": "Go", "run": ["true"]}
        actions.ACTIONS_FILE.parent.mkdir()
        for wrote, kept in (
            ([good, {"label": "No action"}, {"run": "x"}, {"label": "Bad", "keys": 5}], [good]),
            ([good] * (actions.MAX_ACTIONS + 1), [good] * actions.MAX_ACTIONS),
            (["text"], []),
        ):
            actions.ACTIONS_FILE.write_text(json.dumps(wrote))
            self.assertEqual(actions.load_actions(), kept)
        actions.ACTIONS_FILE.write_text("{ not json")
        self.assertEqual(actions.load_actions(), [])

    def test_a_command_says_how_it_went(self):
        def python(code, **more):
            return actions.run_custom({"run": [sys.executable, "-c", code], "cwd": str(self.folder), **more})

        self.assertEqual(python("print('Hi')"), "Hi")
        self.assertEqual(python("pass"), "Done")
        self.assertEqual(python("raise SystemExit(3)"), "Failed (3)")
        self.assertEqual(python("print('x' * 500 + 'end')"), "x" * 157 + "end")
        self.assertIn("Did not finish", python("import time; time.sleep(30)", timeout=0.2))
        self.assertIn("Did not finish", actions.run_custom({"run": ["/no/such/program"]}))

    def test_the_device_cannot_name_a_command(self):
        with mock.patch.object(actions.subprocess, "Popen") as popen:
            for name in ("", "reboot", "rm -rf /", "lock; reboot"):
                actions.do_action(name)
            popen.assert_not_called()
            actions.do_action("lock")
            popen.assert_called_once_with(actions.ACTIONS["lock"][actions.OS_NAME])


class PlayMode(DaemonCase):
    async def test_the_game_is_watched_while_owly_is_a_controller(self):
        seen = []

        async def games(_daemon):
            seen.append("watching")
            await asyncio.sleep(60)

        with mock.patch.object(watch, "games", games):
            self.hear(cmd="play", on=True)
            self.hear(cmd="play", on=True)  # said twice, watched once
            await asyncio.sleep(0.01)
            task = self.daemon.game_watch
            self.assertEqual(seen, ["watching"])
            self.hear(cmd="play", on=False)
            await asyncio.sleep(0.01)
        self.assertTrue(task.cancelled())
        self.assertIsNone(self.daemon.game_watch)


if __name__ == "__main__":
    unittest.main()
