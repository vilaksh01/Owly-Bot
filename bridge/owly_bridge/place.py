# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Where you are, and the weather there.

Owly has no GPS. You say where you are (or this computer works it out, if you let it), and the weather for that place
comes from Open-Meteo, which needs no account or key. Only a place name or two coordinates leave this computer.
"""

import json
import math
import os
import sys
import urllib.parse
import urllib.request
from pathlib import Path

from owly_bridge.client import to_daemon
from owly_bridge.where import where_am_i

PLACE_FILE = Path(os.environ.get("OWLY_PLACE", Path.home() / ".owly" / "place.json"))


def web_json(address, timeout=10):
    request = urllib.request.Request(address, headers={"User-Agent": "owly-bridge"})
    with urllib.request.urlopen(request, timeout=timeout) as reply:
        return json.loads(reply.read(200000))


def find_place(name):
    """The first match for a town or city, as {name, lat, lon}, or None."""
    query = urllib.parse.urlencode({"name": name, "count": 1, "language": "en", "format": "json"})
    found = (web_json("https://geocoding-api.open-meteo.com/v1/search?" + query).get("results") or [None])[0]
    if not found or "latitude" not in found or "longitude" not in found:
        return None
    return {
        "name": str(found.get("name", name))[:23],
        "lat": round(float(found["latitude"]), 3),
        "lon": round(float(found["longitude"]), 3),
    }


def place_message(place):
    if not place:
        return {"cmd": "place", "off": True}
    return {"cmd": "place", "name": str(place["name"])[:23], "lat": place["lat"], "lon": place["lon"]}


def weather_message(data):
    """Open-Meteo's forecast for today as the line Owly takes, or None if it is not what we asked for."""
    try:
        now, day = data["current"], data["daily"]
        return {
            "cmd": "weather",
            "t": round(float(now["temperature_2m"]) * 10),
            "code": int(now["weather_code"]),
            "day": int(now.get("is_day", 1)),
            "hi": round(float(day["temperature_2m_max"][0])),
            "lo": round(float(day["temperature_2m_min"][0])),
            "rain": round(float(day["precipitation_probability_max"][0] or 0)),
            "wind": round(float(now.get("wind_speed_10m", 0))),
        }
    except (KeyError, IndexError, TypeError, ValueError):
        return None


def fetch_weather(place):
    query = urllib.parse.urlencode(
        {
            "latitude": place["lat"],
            "longitude": place["lon"],
            "forecast_days": 1,
            "timezone": "auto",
            "current": "temperature_2m,weather_code,is_day,wind_speed_10m",
            "daily": "temperature_2m_max,temperature_2m_min,precipitation_probability_max",
        }
    )
    return weather_message(web_json("https://api.open-meteo.com/v1/forecast?" + query))


def read_place():
    try:
        place = json.loads(PLACE_FILE.read_text())
        float(place["lat"]), float(place["lon"]), str(place["name"])
        return place
    except (OSError, ValueError, KeyError, TypeError):
        return None


def moved_far(place, lat, lon, km=2.0):
    """Whether (lat, lon) is more than `km` from the saved place: a flat-earth guess is plenty here."""
    dy = (lat - float(place["lat"])) * 111.0
    dx = (lon - float(place["lon"])) * 111.0 * max(0.2, abs(math.cos(math.radians(lat))))
    return dx * dx + dy * dy > km * km


def run_place(args):
    if args.off:
        try:
            PLACE_FILE.unlink()
        except OSError:
            pass
        to_daemon(place_message(None))
        print("Place forgotten.")
        return
    if args.here:
        found, hint = where_am_i(build=True)
        if not found:
            print("Could not tell where this computer is.", hint)
            sys.exit(1)
        lat, lon = found
        name = " ".join(args.name) or "Here"
        place = {"name": name[:23], "lat": round(lat, 3), "lon": round(lon, 3)}
        if args.follow:
            place["follow"] = True
    elif args.name:
        try:
            place = find_place(" ".join(args.name))
        except (OSError, ValueError) as error:
            print("Could not look it up:", error)
            sys.exit(1)
        if not place:
            print("No such place. Try the name of a nearby town.")
            sys.exit(1)
    else:
        place = read_place()
        print(
            f"Place: {place['name']} (near {place['lat']:.1f}, {place['lon']:.1f})"
            if place
            else "No place yet. Run: owly.py place CITY"
        )
        return
    PLACE_FILE.parent.mkdir(parents=True, exist_ok=True)
    PLACE_FILE.write_text(json.dumps(place))
    to_daemon(place_message(place))
    print(f"Place: {place['name']} (near {place['lat']:.1f}, {place['lon']:.1f})")
