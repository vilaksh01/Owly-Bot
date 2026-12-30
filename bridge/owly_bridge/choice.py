# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Which Owly is yours.

Each Owly ends its name with four characters of its own ("Owly 3A7F"), so that in a room with several, a computer keeps
to the one that was chosen.
"""

import asyncio
import json
import os
import sys
from pathlib import Path

from owly_bridge.system import save_text

DEVICE_FILE = Path(os.environ.get("OWLY_DEVICE", Path.home() / ".owly" / "device.json"))


def owly_name(device, advert):
    name = advert.local_name or device.name or ""
    return name if name == "Owly" or name.startswith("Owly ") else ""


def owly_code(name):
    last = name.rsplit(" ", 1)[-1].upper()
    return last if len(last) == 4 and all(c in "0123456789ABCDEF" for c in last) else ""


def chosen_code():
    try:
        return str(json.loads(DEVICE_FILE.read_text(encoding="utf-8"))["code"]).upper()
    except (OSError, ValueError, KeyError, TypeError):
        return ""


def keep_code(code):
    if code:
        save_text(DEVICE_FILE, json.dumps({"code": code}))
    elif DEVICE_FILE.exists():
        DEVICE_FILE.unlink()


def pick_owly(names, code):
    """The name to connect to: the chosen Owly, or else the only one in range. None if unsure."""
    if code:
        names = [name for name in names if owly_code(name) == code]
    return names[0] if names and len({owly_code(name) for name in names}) == 1 else None


async def owlys_in_range(seconds=8, limit=30):
    from bleak import BleakScanner

    try:
        found = await asyncio.wait_for(BleakScanner.discover(timeout=seconds, return_adv=True), limit)
    except asyncio.TimeoutError:  # some computers without Bluetooth never answer
        raise OSError("Bluetooth does not answer. Is it on?") from None
    pairs = ((owly_name(device, advert), device) for device, advert in found.values())
    return {name: device for name, device in pairs if name}


def run_device(args):
    """Say which Owly this computer talks to, or choose it."""
    if args.forget:
        keep_code("")
        print("Forgotten: the next Owly found on its own will be used.")
        return
    code = (args.code or "").upper()
    if not code:
        print("Looking for Owlys...")
        try:
            names = sorted(asyncio.run(owlys_in_range()))
        except Exception as error:  # no Bluetooth, or no permission to use it
            print("Could not look:", error)
            return
        print("In range:", ", ".join(names) if names else "none")
        codes = sorted({owly_code(name) for name in names} - {""})
        if len(codes) > 1 and sys.stdin.isatty():
            try:
                code = input("Type the four characters of yours (Settings > About on Owly): ").strip().upper()
            except EOFError:
                code = ""
        if not code:
            print(f"Yours: {chosen_code()}" if chosen_code() else "None chosen yet.")
            return
    if not owly_code("Owly " + code):
        print("That is not an Owly's code: it is four characters, 0-9 and A-F.")
        sys.exit(1)
    keep_code(code)
    print(f"This computer now keeps to Owly {code}.")
