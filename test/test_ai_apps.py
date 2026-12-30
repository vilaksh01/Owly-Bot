# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What an AI app may ask Owly for: through MCP, and as a gadget of a Muse."""

import unittest
from unittest import mock

import support  # noqa: F401
from owly_bridge import lua_apps, mcp
from owly_bridge.muse import MuseCommands


class AiAppCase(unittest.TestCase):
    def setUp(self):
        self.heard, self.answer = [], {"decision": "once", "error": ""}

        def to_daemon(message, wait=0.0):
            self.heard.append(message)
            return self.answer

        for patch in (
            mock.patch.object(mcp, "to_daemon", to_daemon),
            mock.patch.object(lua_apps, "to_daemon", to_daemon),
            mock.patch.object(mcp, "daemon_up", lambda: self.up),
        ):
            patch.start()
            self.addCleanup(patch.stop)
        self.up = True


class Mcp(AiAppCase):
    def rpc(self, method, **params):
        return mcp.mcp_reply({"jsonrpc": "2.0", "id": 1, "method": method, "params": params})

    def call(self, tool, /, **arguments):
        return self.rpc("tools/call", name=tool, arguments=arguments)["result"]

    def test_introduces_itself(self):
        self.assertEqual(self.rpc("initialize", protocolVersion="x")["result"]["protocolVersion"], "x")
        self.assertIsNone(mcp.mcp_reply({"jsonrpc": "2.0", "method": "notifications/initialized"}))
        self.assertEqual(self.rpc("nonsense")["error"]["code"], -32601)

    def test_offers_three_tools(self):
        names = [tool["name"] for tool in self.rpc("tools/list")["result"]["tools"]]
        self.assertEqual(names, ["owl_notify", "owl_ask", "owl_run_app"])

    def test_each_tool_is_an_ordinary_message(self):
        self.assertEqual(self.call("owl_ask", action="deploy", detail="to test")["content"][0]["text"], "yes")
        self.call("owl_run_app", name="../../ga me", code="owly.flip()")
        self.call("owl_notify", title="t" * 90, body="b")
        self.assertEqual([message["cmd"] for message in self.heard], ["ask", "app", "note"])
        self.assertEqual(self.heard[1]["name"], "mcp-game.lua", "a name must not leave the apps folder")
        self.assertEqual(len(self.heard[2]["title"]), 40)

    def test_says_what_went_wrong(self):
        self.assertTrue(self.call("owl_run_app", name="x", code=" ")["isError"])
        self.up = False
        self.assertTrue(self.call("owl_notify")["isError"])


class Muse(AiAppCase):
    def test_offers_the_same_three_and_nothing_else(self):
        specs = MuseCommands().specs()
        self.assertEqual(sorted(specs), ["owly.ask", "owly.notify", "owly.run_app"])
        self.assertEqual(set(specs["owly.ask"]["required"]["action"]), {"type", "description"})
        for name in ("system.run", "file.read", "file.write", "owl_notify", ""):
            with self.subTest(name):
                self.assertFalse(MuseCommands().run(name, {"command": "id"})["ok"])

    def test_an_app_waits_for_a_yes(self):
        app = {"name": "ball", "code": "owly.flip()"}
        self.assertTrue(MuseCommands().run("owly.run_app", app, 1000)["ok"])
        self.assertEqual(
            [(m["cmd"], m.get("agent"), m.get("name")) for m in self.heard],
            [("ask", "muse", None), ("app", None, "muse-ball.lua")],
        )

    def test_no_means_no(self):
        self.answer = {"decision": "deny", "error": ""}
        self.assertFalse(MuseCommands().run("owly.run_app", {"name": "ball", "code": "owly.flip()"})["ok"])
        self.assertEqual([message["cmd"] for message in self.heard], ["ask"])

    def test_a_note_needs_no_yes(self):
        self.assertTrue(MuseCommands().run("owly.notify", {"title": "Hi", "body": "b"})["ok"])
        self.assertEqual(self.heard[-1]["app"], "Muse")


if __name__ == "__main__":
    unittest.main()
