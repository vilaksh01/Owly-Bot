# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What is playing on this computer, and moving it."""

import asyncio
import json
import re
import shutil

from owly_bridge.system import OS_NAME, output, run_ok

# Browsers that can be asked for their tabs, and what each calls a tab's title.
MAC_BROWSERS = (
    ("Google Chrome", "title"),
    ("Brave Browser", "title"),
    ("Microsoft Edge", "title"),
    ("Arc", "title"),
    ("Safari", "name"),
)


def mac_browser_track():
    """A YouTube Music (or YouTube) tab, without installing anything. Only tabs on those two
    sites are looked at, and only the title is kept. No artist or progress this way."""
    audible = "Playing audio" in output(["pmset", "-g", "assertions"])
    for app, title in MAC_BROWSERS:
        if not output(["pgrep", "-x", app]):
            continue
        for site, name in (("music.youtube.com", "YouTube Music"), ("youtube.com/watch", "YouTube")):
            if name == "YouTube" and not audible:
                continue  # an open video that is quiet is not "now playing"
            found = output(
                [
                    "osascript",
                    "-e",
                    f"""tell application "{app}"
                repeat with w in windows
                    repeat with t in tabs of w
                        if URL of t contains "{site}" then return {title} of t
                    end repeat
                end repeat
            end tell
            return """
                    "",
                ],
                timeout=20,
            )  # the first time, macOS asks you to allow this
            found = re.sub(r"^\(\d+\)\s*", "", found)
            suffix = " - " + name
            if found.endswith(suffix):
                return {
                    "title": found[: -len(suffix)],
                    "artist": "",
                    "app": name,
                    "playing": audible,
                    "dur": 0,
                    "pos": 0,
                }
    return None


def now_playing_mac():
    # media-control (optional, `brew install media-control`) also sees browsers.
    if shutil.which("media-control"):
        try:
            info = json.loads(output(["media-control", "get", "--now"]) or "null")
        except ValueError:
            info = None
        if info and info.get("title"):
            bundle = str(info.get("bundleIdentifier", ""))
            track = {
                "title": info["title"],
                "artist": info.get("artist", ""),
                "app": bundle.split(".")[-1],
                "playing": bool(info.get("playing")),
                "dur": info.get("duration") or 0,
                "pos": info.get("elapsedTimeNow") or info.get("elapsedTime") or 0,
            }
            if "repeatMode" in info:  # 1 off, 2 one, 3 all; shuffle: 1 off, 2 albums, 3 tracks
                track["rep"] = {2: 1, 3: 2}.get(info["repeatMode"], 0)
            if "shuffleMode" in info:
                track["shuf"] = int(info["shuffleMode"] > 1)
            return track
    paused = None
    for app, divisor, modes in (
        ("Spotify", 1000, "shuffling & tab & repeating"),
        ("Music", 1, "shuffle enabled & tab & song repeat"),
    ):
        if not output(["pgrep", "-x", app]):
            continue
        script = f"""tell application "{app}"
            set t to current track
            set now to (player state as string) & tab & (name of t) & tab & (artist of t)
            return now & tab & (duration of t) & tab & player position & tab & {modes}
        end tell"""
        parts = output(["osascript", "-e", script]).split("\t")
        if len(parts) == 7:
            state, title, artist, length, position, shuffle, repeat = parts
            track = {
                "title": title,
                "artist": artist,
                "app": app,
                "playing": state == "playing",
                "dur": float(length.replace(",", ".")) / divisor,
                "pos": float(position.replace(",", ".")),
                "shuf": int(shuffle == "true"),
                "rep": {"one": 1, "all": 2, "true": 2}.get(repeat, 0),
            }
            if track["playing"]:
                return track
            paused = track
    web = mac_browser_track()
    if web and (web["playing"] or not paused):
        return web
    return paused


def now_playing_linux():
    if not shutil.which("playerctl"):
        return None
    form = "{{status}}\t{{title}}\t{{artist}}\t{{mpris:length}}\t{{position}}\t{{playerName}}"
    parts = output(["playerctl", "metadata", "--format", form]).split("\t")
    if len(parts) != 6 or not parts[1]:
        return None
    track = {
        "title": parts[1],
        "artist": parts[2],
        "app": parts[5],
        "playing": parts[0] == "Playing",
        "dur": int(parts[3] or 0) / 1e6,
        "pos": int(parts[4] or 0) / 1e6,
    }
    loop, shuffle = (
        output(["playerctl", "loop"]),
        output(["playerctl", "shuffle"]),
    )  # players that cannot say, are skipped
    if loop:
        track["rep"] = {"Track": 1, "Playlist": 2}.get(loop, 0)
    if shuffle:
        track["shuf"] = int(shuffle == "On")
    return track


async def windows_session():
    """The player in use, or None. An ImportError when the package for it is missing."""
    try:
        from winrt.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
    except ImportError:  # its older name, which computers set up before still have
        from winsdk.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
    return (await Manager.request_async()).get_current_session()


def plain(value):
    """What the player said: the older package wraps some answers in an object."""
    return getattr(value, "value", value)


async def now_playing_windows():
    try:
        session = await windows_session()
        if not session:
            return None
        props = await session.try_get_media_properties_async()
        timeline = session.get_timeline_properties()
        info = session.get_playback_info()
        track = {
            "title": props.title,
            "artist": props.artist,
            "app": session.source_app_user_model_id.split("!")[-1].split(".")[0],
            "playing": int(info.playback_status) == 4,
            "dur": timeline.end_time.total_seconds(),
            "pos": timeline.position.total_seconds(),
        }
        if info.auto_repeat_mode is not None:  # 0 none, 1 track, 2 list
            track["rep"] = int(plain(info.auto_repeat_mode))
        if info.is_shuffle_active is not None:
            track["shuf"] = int(bool(plain(info.is_shuffle_active)))
        return track
    except (ImportError, OSError):
        return None


async def now_playing():
    if OS_NAME == "windows":
        return await now_playing_windows()
    return await asyncio.to_thread(now_playing_mac if OS_NAME == "mac" else now_playing_linux)


REPEAT_ORDER = {0: 2, 2: 1, 1: 0}  # off, all, one, off: the order players use


def mode_command(what, track):
    """The command that advances shuffle or repeat on the player in use, or None where nothing can."""
    rep, shuf = track.get("rep") or 0, track.get("shuf") or 0
    after = REPEAT_ORDER.get(rep, 0)
    if OS_NAME == "mac":
        if shutil.which("media-control"):
            if what == "repeat":
                return ["media-control", "repeat", ("off", "track", "playlist")[after]]
            return ["media-control", "shuffle", "off" if shuf else "tracks"]
        app = track.get("app")
        if app == "Music":
            script = (
                f"set song repeat to {('off', 'one', 'all')[after]}"
                if what == "repeat"
                else f"set shuffle enabled to {'false' if shuf else 'true'}"
            )
        elif app == "Spotify":  # it can only repeat everything
            script = (
                f"set repeating to {'false' if rep else 'true'}"
                if what == "repeat"
                else f"set shuffling to {'false' if shuf else 'true'}"
            )
        else:
            return None
        return ["osascript", "-e", f'tell application "{app}" to {script}']
    if OS_NAME == "linux" and shutil.which("playerctl"):
        if what == "repeat":
            return ["playerctl", "loop", ("None", "Track", "Playlist")[after]]
        return ["playerctl", "shuffle", "Off" if shuf else "On"]
    return None


async def advance(what):
    """Step shuffle or repeat on to its next setting, as the device's button asks. "" when done,
    else the reason it was not."""
    if what not in ("shuffle", "repeat"):
        return "Unknown"
    track = await now_playing()
    if not track:
        return "Nothing is playing"
    if OS_NAME == "windows":
        try:
            session = await windows_session()
            if not session:
                return "No player"
            if what == "repeat":
                mode = plain(session.get_playback_info().auto_repeat_mode)
                if mode is None:
                    return "This player cannot"
                after = REPEAT_ORDER.get(int(mode), 0)  # Windows has the same numbers
                await session.try_change_auto_repeat_mode_async(type(mode)(after))
            else:
                await session.try_change_shuffle_active_async(not track.get("shuf"))
            return ""
        except ImportError:
            return "Run the Owly installer again"
        except OSError as error:
            return str(error)[:60]
    command = await asyncio.to_thread(mode_command, what, track)
    if not command:
        return "This player cannot"
    ok, why = await asyncio.to_thread(run_ok, command)
    return "" if ok else (why or "The player refused")


def seek_command(seconds):
    """The command that moves the player to this second, or None where nothing can."""
    if OS_NAME == "mac":
        if shutil.which("media-control"):
            return ["media-control", "seek", str(seconds)]
        for app in ("Spotify", "Music"):  # the two players that can be told, whichever is open
            if output(["pgrep", "-x", app]):
                return ["osascript", "-e", f'tell application "{app}" to set player position to {seconds}']
    elif OS_NAME == "linux" and shutil.which("playerctl"):
        return ["playerctl", "position", str(seconds)]
    return None


async def seek(seconds):
    """Jump to a second of what is playing. The device only says where; how is decided here."""
    if not isinstance(seconds, (int, float)) or not 0 <= seconds < 86400:
        return
    seconds = round(float(seconds), 1)
    if OS_NAME == "windows":
        try:
            session = await windows_session()
            if session:
                await session.try_change_playback_position_async(int(seconds * 10_000_000))  # 100 ns steps
        except (ImportError, OSError):
            pass
        return
    command = await asyncio.to_thread(seek_command, seconds)
    if command:
        await asyncio.to_thread(output, command)
