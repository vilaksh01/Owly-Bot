# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The Bluetooth link, with a stand-in for bleak, and which Owly it picks."""

import asyncio
import json
import sys
import types
import unittest
from unittest import mock

import support  # noqa: F401
from owly_bridge.choice import owly_code, owlys_in_range, pick_owly
from owly_bridge.service import daemon as service
from owly_bridge.service import link, watch


class Choice(unittest.TestCase):
    def test_the_code_is_in_the_name(self):
        for name, code in (("Owly 3A7F", "3A7F"), ("Owly Play 3A7F", "3A7F"), ("Owly", ""), ("Owly Play", "")):
            self.assertEqual(owly_code(name), code)

    def test_never_guesses_between_two(self):
        self.assertEqual(pick_owly(["Owly 3A7F"], ""), "Owly 3A7F")
        self.assertIsNone(pick_owly(["Owly 3A7F", "Owly 91C0"], ""))
        self.assertIsNone(pick_owly([], ""))

    def test_keeps_to_the_chosen_one(self):
        self.assertEqual(pick_owly(["Owly 3A7F", "Owly 91C0"], "91C0"), "Owly 91C0")
        self.assertIsNone(pick_owly(["Owly 3A7F"], "91C0"))

    def test_bluetooth_that_never_answers_is_not_waited_for(self):
        async def discover(**_):
            await asyncio.Event().wait()

        bleak = types.SimpleNamespace(BleakScanner=types.SimpleNamespace(discover=discover))
        with mock.patch.dict(sys.modules, bleak=bleak), self.assertRaisesRegex(OSError, "does not answer"):
            asyncio.run(owlys_in_range(limit=0.01))


class Client:
    """What the link uses of bleak's client. The newest one is Client.last."""

    def __init__(self, device, disconnected_callback):
        self.drop, self.services, self.written = disconnected_callback, self, b""
        Client.last = self

    async def __aenter__(self):
        return self

    async def __aexit__(self, *_):
        return False

    def get_characteristic(self, _uuid):
        return types.SimpleNamespace(max_write_without_response_size=40)

    async def start_notify(self, _uuid, heard):
        self.heard = heard

    async def write_gatt_char(self, _rx, data, response):
        assert len(data) <= 40 and response
        self.written += bytes(data)


async def quiet(_daemon):
    await asyncio.sleep(60)


class Bluetooth(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.mine, other = (types.SimpleNamespace(name=name) for name in ("Owly 3A7F", "Owly 11B2"))
        self.in_range, self.kept = {"Owly 3A7F": self.mine, "Owly 11B2": other}, []

        async def owlys_in_range():
            return self.in_range

        bleak = types.SimpleNamespace(BleakClient=Client, BleakScanner=None)
        for patch in (
            mock.patch.dict(sys.modules, bleak=bleak),
            mock.patch.object(link, "owlys_in_range", owlys_in_range),
            mock.patch.object(link, "keep_code", self.kept.append),
            mock.patch.object(service, "load_actions", list),
            mock.patch.multiple(watch, media=quiet, accounts=quiet, notes=quiet),
        ):
            patch.start()
            self.addCleanup(patch.stop)
        self.daemon = service.Daemon()

    async def test_finds_the_only_one(self):
        self.assertEqual(await self.daemon.link.find(""), (None, None), "two in range: it must not guess")
        del self.in_range["Owly 11B2"]
        self.assertEqual(await self.daemon.link.find(""), (self.mine, "Owly 3A7F"))

    async def test_from_connecting_to_the_link_dropping(self):
        staying = asyncio.create_task(self.daemon.link.stay(self.mine, "Owly 3A7F", ""))
        await asyncio.sleep(0.05)
        self.assertEqual(self.kept, ["3A7F"], "it paired, so it is yours")
        said = [json.loads(line) for line in Client.last.written.splitlines()]
        self.assertEqual([message.get("cmd") for message in said], [None, "hello", "actions"])
        self.assertIn("time", said[0])
        self.daemon.dirty = False
        Client.last.heard(None, bytearray(b'{"cmd":"di'))
        Client.last.heard(None, bytearray(b'rty"}\n'))
        self.assertTrue(self.daemon.dirty, "a message in two pieces")
        self.assertEqual(len(self.daemon.started), 3)
        Client.last.drop(None)
        await asyncio.wait_for(staying, 1)
        await asyncio.sleep(0)
        self.assertFalse(self.daemon.started, "still watching after the link dropped")
        self.assertFalse(await self.daemon.send({"cmd": "hello"}), "there is nobody to send to")


if __name__ == "__main__":
    unittest.main()
