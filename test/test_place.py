# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Place and weather. Nothing leaves the computer: the lookups are answered from a table."""

import argparse
import contextlib
import io
import json
import unittest
from unittest import mock

from support import DaemonCase, FolderCase
from owly_bridge import place
from owly_bridge.service import daemon as service
from owly_bridge.system import HOST
from owly_bridge.where import parse_here

FOUND = {"name": "Springfield", "latitude": 39.7817, "longitude": -89.6501, "country": "US"}
SPRINGFIELD = {"name": "Springfield", "lat": 39.782, "lon": -89.65}
FORECAST = {
    "current": {"temperature_2m": 21.44, "weather_code": 61, "is_day": 0, "wind_speed_10m": 12.6},
    "daily": {"temperature_2m_max": [24.5], "temperature_2m_min": [-3.4], "precipitation_probability_max": [80]},
}


class Lookups(FolderCase):
    def setUp(self):
        super().setUp()
        self.asked = []

        def web_json(address, timeout=10):
            self.asked.append(address)
            if "geocoding" not in address:
                return FORECAST
            return {"results": [FOUND]} if "Springfield" in address else {}

        for patch in (
            mock.patch.object(place, "web_json", web_json),
            mock.patch.object(place, "PLACE_FILE", self.folder / "sub" / "place.json"),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def test_finds_a_town(self):
        self.assertEqual(place.find_place("Springfield"), SPRINGFIELD)
        self.assertIsNone(place.find_place("Nowhere"))
        self.assertIn("name=Springfield", self.asked[0])

    def test_asks_only_for_the_place(self):
        self.assertEqual(
            place.fetch_weather(SPRINGFIELD),
            {"cmd": "weather", "t": 214, "code": 61, "day": 0, "hi": 24, "lo": -3, "rain": 80, "wind": 13},
        )
        self.assertIn("latitude=39.782", self.asked[-1])
        self.assertIn("forecast_days=1", self.asked[-1])
        self.assertNotIn("owly", self.asked[-1].lower())

    def test_the_command_keeps_and_forgets_it(self):
        def run(*name, off=False):
            with mock.patch.object(place, "to_daemon") as told, contextlib.redirect_stdout(io.StringIO()):
                place.run_place(argparse.Namespace(name=list(name), off=off, here=False, follow=False))
            return told.call_args[0][0]

        self.assertIsNone(place.read_place())
        self.assertEqual(run("Springfield"), {"cmd": "place", **SPRINGFIELD})
        self.assertEqual(place.read_place(), SPRINGFIELD)
        self.assertEqual(run(off=True), {"cmd": "place", "off": True})
        self.assertIsNone(place.read_place())

    def test_a_damaged_file_is_no_place(self):
        place.PLACE_FILE.parent.mkdir()
        place.PLACE_FILE.write_text('{"name": 5}')
        self.assertIsNone(place.read_place())


class Messages(unittest.TestCase):
    def test_a_long_name_is_cut(self):
        self.assertEqual(
            place.place_message({"name": "A" * 40, "lat": 1.5, "lon": 2.5}),
            {"cmd": "place", "name": "A" * 23, "lat": 1.5, "lon": 2.5},
        )
        self.assertEqual(place.place_message(None), {"cmd": "place", "off": True})

    def test_half_a_forecast_is_none(self):
        now = {"temperature_2m": 1, "weather_code": 0}
        day = {"temperature_2m_max": [2], "temperature_2m_min": [0], "precipitation_probability_max": [None]}
        for data in ({}, {"current": {}}, {"current": now, "daily": {**day, "temperature_2m_max": []}}):
            self.assertIsNone(place.weather_message(data))
        self.assertEqual(place.weather_message({"current": now, "daily": day})["rain"], 0)

    def test_what_a_location_tool_prints(self):
        self.assertEqual(parse_here("48.8566 2.3522"), (48.8566, 2.3522))
        self.assertEqual(parse_here("Latitude: -33.8688\nLongitude: 151.2093\nAccuracy: 65 m"), (-33.8688, 151.2093))
        for text in ("0.0 0.0", "nothing", "95.0 10.0"):
            self.assertIsNone(parse_here(text))


class TypedOnOwly(DaemonCase):
    """A town typed on Owly is looked up here, and the answer goes back."""

    async def ask_for(self, name, answer):
        file = self.folder / "place.json"
        weather = {"cmd": "weather", "t": 100}
        with mock.patch.multiple(
            service, PLACE_FILE=file, find_place=mock.Mock(side_effect=[answer]), fetch_weather=lambda _place: weather
        ):
            await self.daemon.find_town(name)
        return file

    async def test_found(self):
        file = await self.ask_for("Springfield", SPRINGFIELD)
        self.assertEqual([message["cmd"] for message in self.wire], ["place", "weather"])
        self.assertEqual(json.loads(file.read_text()), SPRINGFIELD)

    async def test_not_found_and_offline(self):
        for answer, problem in ((None, "Not found"), (OSError("offline"), "No internet")):
            self.wire.clear()
            await self.ask_for("Nowhere", answer)
            self.assertEqual(self.wire, [{"cmd": "did", "what": "place", "host": HOST, "problem": problem}])


if __name__ == "__main__":
    unittest.main()
