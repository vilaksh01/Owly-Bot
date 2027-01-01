# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What the service looks at by itself, each in a loop of its own, and tells the device when it changes."""

import asyncio
import json
import os
import shutil
import time
from pathlib import Path

from owly_bridge.agents.accounts import account_label, account_names, claude_accounts
from owly_bridge.agents.codex import CodexLog
from owly_bridge.agents.limits import claude_program, claude_usage, codexbar_read
from owly_bridge.agents.transcript import was_interrupted
from owly_bridge.computer import Computer
from owly_bridge.desk.games import GAME_WORDS
from owly_bridge.desk.media import now_playing
from owly_bridge.notes import SYNC_FILE, folder_stamp, sync_config, sync_folder
from owly_bridge.place import PLACE_FILE, fetch_weather, moved_far, place_message, read_place
from owly_bridge.system import HOST, foreground_app, idle_seconds, save_text
from owly_bridge.update import allowed
from owly_bridge.where import where_am_i

WEATHER_EVERY = 1800
UPDATE_FIRST, UPDATE_EVERY, UPDATE_RETRY = 120, 24 * 3600, 3600
COMPUTER_EVERY = 5  # the graph on the device counts on it


async def media(daemon):
    """What this computer is playing."""
    sent, at = None, 0.0
    while True:
        track = await now_playing()
        if track:
            key = (track["title"], track["artist"], track["playing"], track.get("rep"), track.get("shuf"))
            drift = 0.0
            if sent and track["dur"]:  # without a length there is no position to follow
                expected = sent[1] + (time.time() - at if sent[0][2] else 0)
                drift = abs(track["pos"] - expected)
            if key != (sent and sent[0]) or drift > 3:
                modes = {k: track[k] for k in ("rep", "shuf") if k in track}  # not every player can say
                await daemon.send(
                    {
                        "cmd": "np",
                        "title": str(track["title"])[:64],
                        "artist": str(track["artist"])[:40],
                        "app": str(track["app"])[:16],
                        "playing": track["playing"],
                        "dur": round(track["dur"]),
                        "pos": round(track["pos"]),
                        **modes,
                    }
                )
                sent, at = (key, track["pos"]), time.time()
        elif sent:
            await daemon.send({"cmd": "np", "title": "", "playing": False})
            sent = None
        await woken(daemon.nudge, 2)  # a change you asked for does not wait out the two seconds


async def woken(event, seconds):
    """Wait that long, or until the event is set."""
    try:
        await asyncio.wait_for(event.wait(), seconds)
    except asyncio.TimeoutError:
        pass
    event.clear()


async def notes(daemon):
    """Keep the chosen folder and the device in step, when either of them changes."""
    stamp = None
    daemon.dirty = True
    while True:
        await asyncio.sleep(2)
        try:
            folder = sync_config().get("folder")
            if not folder:
                stamp = None
                continue
            folder = Path(folder)
            if not daemon.dirty and folder_stamp(folder) == stamp:
                continue
            daemon.dirty = False
            config = sync_config()
            state = config.setdefault("state", {}).setdefault(str(folder), {})
            did = await sync_folder(daemon.ask_device, folder, state)
            if did is None:
                daemon.dirty = True  # no answer: try again
                await asyncio.sleep(10)
                continue
            for line in did:
                print("notes:", line)
            latest = sync_config()  # the folder may have been changed meanwhile
            latest.setdefault("state", {})[str(folder)] = state
            save_text(SYNC_FILE, json.dumps(latest, indent=1))
            stamp = folder_stamp(folder)
        except (OSError, ValueError, KeyError, TypeError) as error:
            print("notes:", error)
            await asyncio.sleep(20)


async def accounts(daemon):
    while True:
        await announce_accounts(daemon)
        await asyncio.sleep(30)


async def announce_accounts(daemon):
    """Say which accounts this computer is signed in to, so each gets its own card."""
    found = await asyncio.to_thread(claude_accounts, tuple(daemon.folders))
    labels = account_names([email for _, email in found])
    for gone in daemon.accounts - set(labels.values()):
        await daemon.send({"cmd": "usage", "agent": "claude", "acct": gone, "host": ""})
    daemon.accounts = set(labels.values())
    for folder, email in found:
        used = await asyncio.to_thread(daemon.meter.total, folder)
        await daemon.send({"cmd": "usage", "agent": "claude", "acct": labels[email], "host": HOST, "tok": used})


async def codex(daemon):
    """The limits and tokens Codex keeps on this computer."""
    log, name = CodexLog(), account_label("codex", None)
    sent, at = None, 0.0
    while True:
        try:
            found = await asyncio.to_thread(log.read)
        except (OSError, ValueError) as error:
            print("codex:", error)
            found = None
        if found:
            daemon.codex_known = "h5" in found or "d7" in found
            news = {k: v for k, v in found.items() if not k.endswith("in")}  # the time to a reset always changes
            if news != sent or time.time() - at > 600:
                sent, at = news, time.time()
                message = {"cmd": "usage", "agent": "codex", "acct": name, "host": HOST, **found}
                await daemon.keep(("usage", "codex", name), message)
        await asyncio.sleep(20)


async def codexbar(daemon):
    """The limits CodexBar knows, if it is installed. Ends at once without it."""
    tool = os.environ.get("OWLY_CODEXBAR") or shutil.which("codexbar")
    while tool:
        known = {"claude": daemon.usage_known, "codex": daemon.codex_known}
        for provider in (name for name in known if not known[name]):  # only what is not known first hand
            message = await asyncio.to_thread(codexbar_read, tool, provider)
            if message:
                await daemon.keep(("usage", message["acct"]), message)
        await asyncio.sleep(120)


async def claude_limits(daemon):
    """The real limits of each signed-in account."""
    program = await asyncio.to_thread(claude_program)
    while program:
        found = await asyncio.to_thread(claude_accounts, tuple(daemon.folders))
        names = account_names([email for _, email in found])
        for folder, email in found:
            limits = await asyncio.to_thread(claude_usage, program, folder)
            if limits is None:
                print("usage limits: update Claude Code to have them shown")
                return
            if limits:
                daemon.usage_known = True
                await daemon.keep(
                    ("usage", names[email]),
                    {"cmd": "usage", "agent": "claude", "acct": names[email], "host": HOST, **limits},
                )
        await asyncio.sleep(45)  # never more often than this
        await woken(daemon.usage_due, 135)


async def presence(daemon):
    """Whether you are at this computer: at once when that changes."""
    told, active = 0.0, None
    while True:
        idle = await asyncio.to_thread(idle_seconds)
        if idle is None:
            return
        news = (idle < 5) != active or time.time() - told > 20
        if news and await daemon.send({"cmd": "presence", "idle": int(idle)}):
            told, active = time.time(), idle < 5
        await asyncio.sleep(2)


async def computer(daemon):
    """How busy this computer is. Ends at once on a system that will not say."""
    here = Computer()
    while True:
        try:
            reading = await asyncio.to_thread(here.read)
        except (OSError, AttributeError, ValueError) as error:
            print("computer:", error)
            return
        if reading:
            await daemon.send({"cmd": "pc", "host": HOST, **reading})
        await asyncio.sleep(COMPUTER_EVERY)


async def newer(daemon):
    """A newer bridge: soon after the start, then once a day, or in an hour if that failed.

    Not while an agent waits for your answer."""
    await asyncio.sleep(UPDATE_FIRST)
    while True:
        if daemon.pending:
            await asyncio.sleep(60)
            continue
        looked = True
        if allowed():
            looked, said = await daemon.update()
            print("update:", said)
        await asyncio.sleep(UPDATE_EVERY if looked else UPDATE_RETRY)


async def interrupts(daemon):
    while True:
        await asyncio.sleep(3)
        await notice_interrupts(daemon)


async def notice_interrupts(daemon):
    """A turn you stop with Esc sends no Stop: say so, so that the device does not keep a dot breathing."""
    for session in list(daemon.sessions.values()):
        if not session.last or not session.transcript:
            continue
        saved, message = session.last
        if message.get("state") != "running" or time.time() - saved < 3:
            continue
        if await asyncio.to_thread(was_interrupted, session.transcript):
            session.update({"state": "idle", "msg": "Interrupted"})
            await daemon.send(session.last[1])


async def weather(daemon):
    """The weather for your place: on each new link, then every half hour."""
    link, due, retry, followed = None, 0.0, 0.0, 0.0
    while True:
        await asyncio.sleep(10)
        now, place = time.time(), await asyncio.to_thread(read_place)
        if not (daemon.link.write and place and now >= retry):
            continue
        fresh = daemon.link.write is link and now < due
        if fresh and not place.get("follow"):
            continue
        try:
            if place.get("follow") and now - followed > 600:  # a laptop moves: ask its own location again
                followed = now
                found, _ = await asyncio.to_thread(where_am_i)
                if found and moved_far(place, *found):
                    place = {**place, "lat": round(found[0], 3), "lon": round(found[1], 3)}
                    await asyncio.to_thread(PLACE_FILE.write_text, json.dumps(place))
                    fresh = False
            if fresh:
                continue
            await daemon.send(place_message(place))
            message = await asyncio.to_thread(fetch_weather, place)
        except (OSError, ValueError) as error:  # offline for now
            print("weather:", error)
            message = None
        if message and await daemon.send(message):
            link, due = daemon.link.write, now + WEATHER_EVERY
        else:
            retry = now + 120


async def games(daemon):
    """While Owly is a controller, which game is in front. Only names that look like games are sent."""
    last = ""
    while True:
        name = await asyncio.to_thread(foreground_app)
        if name != last and any(word in name.lower() for word in GAME_WORDS):
            last = name
            await daemon.send({"cmd": "game", "name": name[:28]})
        await asyncio.sleep(3)
