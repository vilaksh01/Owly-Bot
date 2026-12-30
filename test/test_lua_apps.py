# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Putting an app on Owly: over Wi-Fi to a stand-in for its web page, and only after a yes."""

import contextlib
import http.server
import io
import socket
import threading
import unittest
import urllib.parse
from argparse import Namespace
from unittest import mock

from support import FolderCase
from owly_bridge import client, lua_apps

APP = "owly.beep(440, 100)\n"
BYTES = APP.encode()


class Page(http.server.BaseHTTPRequestHandler):
    """Owly's web page, as far as an app needs it. The PIN is 1234."""

    def do_POST(self):
        address = urllib.parse.urlsplit(self.path)
        body = self.rfile.read(int(self.headers["Content-Length"] or 0)).decode("utf-8")
        name = dict(urllib.parse.parse_qsl(address.query)).get("name")
        self.server.asked.append((address.path, name, body))
        right = self.headers["X-Pin"] == "1234"
        said = (self.server.said if address.path == "/api/script" else "ok") if right else "no"
        self.send_response(200 if right else 401)
        self.end_headers()
        self.wfile.write(said.encode())

    def log_message(self, *_):
        pass


class WebCase(FolderCase):
    def setUp(self):
        super().setUp()
        self.server = http.server.HTTPServer(("127.0.0.1", 0), Page)
        self.server.asked, self.server.said = [], "ok"
        self.host = f"127.0.0.1:{self.server.server_port}"
        thread = threading.Thread(target=self.server.serve_forever, args=(0.02,))
        thread.start()
        self.addCleanup(thread.join)
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)


class OverWifi(WebCase):
    def test_is_saved_and_then_run(self):
        self.assertEqual(lua_apps.send_app("my app.lua", APP, self.host, "1234"), "")
        self.assertEqual(self.server.asked, [("/api/script", "my app.lua", APP), ("/api/run", "my app.lua", "")])

    def test_one_with_a_mistake_is_not_run(self):
        self.server.said = "line 1: unexpected symbol"
        self.assertEqual(lua_apps.send_app("a.lua", "x", self.host, "1234"), "line 1: unexpected symbol")
        self.assertEqual(len(self.server.asked), 1)

    def test_says_what_went_wrong(self):
        self.assertEqual(lua_apps.send_app("a.lua", APP, self.host, "0000"), "Wrong PIN")
        with socket.socket() as taken:  # a port where nobody listens
            taken.bind(("127.0.0.1", 0))
            nobody = f"127.0.0.1:{taken.getsockname()[1]}"
            self.assertIn("Cannot reach", lua_apps.send_app("a.lua", APP, nobody, "1234"))


class Adding(WebCase):
    def add(self, source, answer="y"):
        out = io.StringIO()
        with mock.patch("builtins.input", return_value=answer), contextlib.redirect_stdout(out):
            lua_apps.run_add(Namespace(source=str(source), host=self.host, pin="1234"))
        return out.getvalue()

    def file(self, name="a.lua", data=BYTES):
        path = self.folder / name
        path.write_bytes(data)
        return path

    def test_is_shown_and_then_sent(self):
        shown = self.add(self.file(data=b"owly.action('Lock')\x1b[2J\n"))
        self.assertIn("a.lua mentions: action", shown)
        self.assertNotIn("\x1b", shown, "an app must not be able to hide its own lines")
        self.assertEqual(len(self.server.asked), 2)

    def test_anything_but_yes_is_no(self):
        for answer in ("", "n", "yes?", "yy"):
            with self.subTest(answer), self.assertRaisesRegex(SystemExit, "Not added"):
                self.add(self.file(), answer)
        self.assertEqual(self.server.asked, [])

    def test_refuses_what_is_not_an_app(self):
        for source, why in (
            ("http://example.org/a.lua", "Only https"),
            ("file:///etc/passwd", "Only https"),
            (self.folder / "gone.lua", "Could not read"),
            (self.file("a.txt"), "file name"),
            (self.file("b.lua", b"\xff\xfe"), "Could not read"),
            (self.file("c.lua", b"-" * (lua_apps.APP_LIMIT + 1)), "Too long"),
        ):
            with self.subTest(source), self.assertRaisesRegex(SystemExit, why):
                self.add(source)
        self.assertEqual(self.server.asked, [])

    def test_the_longest_app_is_taken(self):
        self.add(self.file(data=b"-" * lua_apps.APP_LIMIT))
        self.assertEqual(len(self.server.asked[0][2]), lua_apps.APP_LIMIT)


class OverTheBridge(FolderCase):
    def test_says_whether_it_runs(self):
        for reply, said in (
            (None, "The bridge is not running: owly.py run"),
            ({}, ""),
            ({"error": "Not now"}, "Not now"),
        ):
            with self.subTest(reply=reply), mock.patch.object(lua_apps, "to_daemon", return_value=reply):
                self.assertEqual(lua_apps.send_app("a.lua", APP), said)

    def test_once_ends_with_how_it_went(self):
        app = self.folder / "a.lua"
        app.write_text(APP)
        for problem, code in (("", 0), ("line 1", 1)):
            with (
                self.subTest(problem),
                mock.patch.object(lua_apps, "send_app", return_value=problem),
                contextlib.redirect_stdout(io.StringIO()),
                self.assertRaises(SystemExit) as ended,
            ):
                lua_apps.run_watch(Namespace(file=str(app), once=True, host="", pin=""))
            self.assertEqual(ended.exception.code, code)


class Client(unittest.TestCase):
    """What a hook meets when the bridge is off, or something else has its port."""

    def answered(self, said):
        with socket.create_server(("127.0.0.1", 0)) as server:

            def answer():
                caller, _ = server.accept()
                with caller:
                    caller.recv(1000)
                    caller.sendall(said)

            thread = threading.Thread(target=answer)
            thread.start()
            with mock.patch.object(client, "PORT", server.getsockname()[1]):
                reply = client.to_daemon({"cmd": "x"})
            thread.join()
        return reply

    def test_a_reply_or_none(self):
        self.assertEqual(self.answered(b'{"a": 1}\n'), {"a": 1})
        for said in (b"", b"HTTP/1.1 400 Bad Request\r\n", b"\xff\xfe\n"):
            with self.subTest(said):
                self.assertIsNone(self.answered(said))

    def test_nobody_there(self):
        with socket.socket() as taken:
            taken.bind(("127.0.0.1", 0))
            with mock.patch.object(client, "PORT", taken.getsockname()[1]):
                self.assertIsNone(client.to_daemon({"cmd": "x"}))
                self.assertFalse(client.daemon_up())


if __name__ == "__main__":
    unittest.main()
