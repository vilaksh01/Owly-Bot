# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The program that keeps running: it passes what this computer says to the device, and does what the device asks."""

import asyncio
import json
import time

from owly_bridge.agents.flow import flow_list
from owly_bridge.agents.project import git_changes, git_log, open_project
from owly_bridge.agents.transcript import TokenMeter
from owly_bridge.client import PORT
from owly_bridge.desk.actions import do_action, load_actions, open_app, run_custom, send_keys
from owly_bridge.desk.keys import keys_allowed, keys_help
from owly_bridge.desk.media import advance, seek
from owly_bridge.place import PLACE_FILE, fetch_weather, find_place, place_message
from owly_bridge.service import watch
from owly_bridge.service.link import Link
from owly_bridge.service.session import Session
from owly_bridge.service.wire import APP_PART, MAX_LINE, fitted, wire_line
from owly_bridge.system import HOST, OS_NAME, to_clipboard
from owly_bridge.update import start_again, update

# Said by the hooks for this computer only, and never sent to the device.
PRIVATE = ("event", "key", "want", "folder", "cwd", "tp", "full", "made", "said")


class Daemon:
    def __init__(self):
        self.link = Link(self.on_device, self.on_connected, self.on_disconnected)
        self.sessions = {}  # session id -> Session
        self.latest = {}  # the last limits and weather, for the next connection: {what: (when, message)}
        self.pending = {}  # ask id -> (future, ask message)
        self.answer = None  # (what is awaited, future) while a sync asks the device something
        self.pushed = None  # (name, future) while an app is on its way to the device
        self.folders = set()  # Claude folders the hooks have mentioned
        self.accounts = set()  # names last announced
        self.meter = TokenMeter()
        self.usage_known = False  # Claude Code is giving its own figures
        self.codex_known = False  # and Codex its own
        self.usage_due = None  # set when an agent finishes: the limits have just moved
        self.nudge = None  # set to look at what is playing now
        self.dirty = True  # notes or tasks may differ from the folder
        self.started = set()  # tasks under way: Python drops one that nobody holds
        self.connected = []  # those that end with the connection
        self.game_watch = None  # names the game in front, while Owly is a controller
        self.replaced = None  # set when there is a newer program in place of this one

    async def main(self, serial_port=None):
        self.replaced = asyncio.Event()
        self.usage_due, self.nudge = asyncio.Event(), asyncio.Event()  # before Python 3.10 these belong to the loop
        server = await asyncio.start_server(self.on_local, "127.0.0.1", PORT, limit=1 << 20)  # a whole reply fits
        async with server:
            for look in (
                watch.codex,
                watch.codexbar,
                watch.claude_limits,
                watch.presence,
                watch.computer,
                watch.newer,
                watch.interrupts,
                watch.weather,
            ):
                self.start(look(self))
            if not keys_allowed():
                print("Deck key shortcuts are off.", keys_help())
            link = self.start(self.link.usb(serial_port) if serial_port else self.link.bluetooth())
            replaced = self.start(self.replaced.wait())
            await asyncio.wait({link, replaced}, return_when=asyncio.FIRST_COMPLETED)
            if link.done():
                link.result()  # what ended it
            return replaced.done()

    def start(self, work):
        """Do this meanwhile."""
        task = asyncio.create_task(work)
        self.started.add(task)
        task.add_done_callback(self.started.discard)
        return task

    async def send(self, message):
        return await self.link.send(message)

    async def keep(self, what, message):
        """Send it, and again to a device that connects later."""
        self.latest[what] = (time.time(), message)
        await self.send(message)

    # ---- the connection
    async def on_connected(self, testing=False):
        now = time.time()
        await self.send({"time": [int(now), int(time.localtime(now).tm_gmtoff)]})
        await self.send({"cmd": "hello", "host": HOST, "os": OS_NAME})
        actions = load_actions()
        await self.send(
            {
                "cmd": "actions",
                "list": [a["label"][:24] for a in actions],
                "icons": [str(a.get("icon", ""))[:8] for a in actions],
            }
        )
        for session in list(self.sessions.values()):
            message = session.replay(now)
            if message:
                await self.send(message)
        for saved, message in list(self.latest.values()):
            passed = {k: max(1, message[k] - int(now - saved)) for k in ("h5in", "d7in") if k in message}
            await self.send({**message, **passed})
        looks = [watch.notes] if testing else [watch.media, watch.accounts, watch.notes]
        self.connected = [self.start(look(self)) for look in looks]

    def on_disconnected(self):
        for task in self.connected:
            task.cancel()
        self.connected = []
        self.play_mode(False)

    # ---- what a program on this computer says
    async def on_local(self, reader, writer):
        """One line from a hook, the status line or a command."""

        async def answer(reply):
            writer.write((json.dumps(reply) + "\n").encode())
            await writer.drain()

        try:
            message = json.loads(await asyncio.wait_for(reader.readline(), 5))
            if not isinstance(message, dict):
                return
            what = message.get("cmd")
            if what == "ask":
                await answer(await self.ask_owner(message))
            elif what == "app":
                await answer({"error": await self.push_app(str(message.get("name", "")), str(message.get("text", "")))})
            elif what == "agent":
                await self.on_agent(message, answer)
            elif what == "meta":
                await self.on_meta(message)
            elif what == "update":
                await answer({"said": (await self.update())[1]})
            elif what == "usage":
                await self.keep(("usage", message.get("acct")), message)
            else:
                await self.send(message)
        except (ValueError, KeyError, OSError, asyncio.TimeoutError):
            pass
        finally:
            writer.close()

    async def update(self):
        """Put the newest bridge in place of this one, and start it. Whether that went well, and how in words."""
        try:
            if not await asyncio.to_thread(update):
                return True, "This is the newest bridge."
        except (OSError, ValueError) as error:
            return False, f"Not updated: {error}"
        asyncio.get_running_loop().call_later(0.5, self.replaced.set)  # once whoever asked has been told
        return True, "Updated. The new bridge is starting."

    async def on_agent(self, message, answer):
        """News from an agent's hook. It may be told to stop, or be handed a message, in return."""
        sid, event = message.get("sid"), message.get("event")
        await self.cancel_asks(message)
        if event == "Stop" and self.usage_due:
            self.usage_due.set()
        if message.get("folder"):
            self.folders.add(str(message["folder"]))
        session = self.sessions.setdefault(sid, Session())
        session.count_tasks(message)
        session.learn(message)
        wire = {k: v for k, v in message.items() if k not in PRIVATE}
        reply = session.collect(event)
        if message.get("want"):  # answer the hook first: the radio can take a moment
            await answer(reply)
        if reply:
            wire["heard"] = True
            if reply.get("say") and event == "Stop":
                wire["state"] = "running"  # it carries on instead of finishing
        if wire.get("state") == "gone":
            del self.sessions[sid]
        else:
            session.update(wire)
            wire.update(session.meta)
        await self.send(wire)

    async def on_meta(self, message):
        """Model and context arrive apart from the session's state: join them."""
        session = self.sessions.setdefault(message.get("sid"), Session())
        meta = {k: message[k] for k in ("model", "ctx") if k in message}
        if session.meta == meta:
            return
        session.meta = meta
        if session.last:  # only who and how it is: repeating the task would start it over
            known = {k: v for k, v in session.last[1].items() if k in ("cmd", "agent", "acct", "host", "sid", "state")}
            await self.send({**known, **meta})

    async def ask_owner(self, message):
        """Put a question on the device. Returns the answer, or {} if none came in time."""
        future = asyncio.get_running_loop().create_future()
        self.pending[message["id"]] = (future, message)
        reply = {}
        if await self.send({k: v for k, v in message.items() if k not in ("sid", "key", "wait")}):
            try:
                reply = await asyncio.wait_for(future, float(message.get("wait", 30)))
            except asyncio.TimeoutError:
                await self.send({"cmd": "cancel", "id": message["id"]})
        self.pending.pop(message["id"], None)
        return reply

    async def cancel_asks(self, message):
        """The question was answered at the computer: take it off the device."""
        event = message.get("event")
        for ask_id, (future, ask) in list(self.pending.items()):
            if ask.get("sid") != message.get("sid") or future.done():
                continue
            if event in ("Stop", "SessionEnd", "UserPromptSubmit") or (
                event == "PostToolUse" and message.get("key") == ask.get("key")
            ):
                future.set_result({})
                await self.send({"cmd": "cancel", "id": ask_id})

    async def push_app(self, name, text):
        """Send an app to the device and have it run there. Returns what went wrong, or ""."""
        pieces = [text[i : i + APP_PART] for i in range(0, len(text), APP_PART)] or [""]
        future = asyncio.get_running_loop().create_future()
        self.pushed = (name, future)
        for number, piece in enumerate(pieces):
            message = {"cmd": "app", "name": name, "part": number, "of": len(pieces), "text": piece}
            if len(wire_line(message)) > MAX_LINE or not await self.send(message):
                return "Owly is not connected"
        try:
            return str((await asyncio.wait_for(future, 8)).get("error", ""))
        except asyncio.TimeoutError:
            return "Owly did not answer: update its firmware, or pair this computer again"

    async def ask_device(self, message):
        """Send one sync message and wait for its answer."""
        cmd = message["cmd"]
        name = {"sync": None, "tasks_put": "tasks"}.get(cmd, message.get("name"))
        kind = {"sync": "sync", "md_get": "md"}.get(cmd, "md_ok")
        future = asyncio.get_running_loop().create_future()
        self.answer = ((kind, name), future)
        if len(wire_line(message)) > MAX_LINE or not await self.send(message):
            return None
        try:
            return await asyncio.wait_for(future, 8)
        except asyncio.TimeoutError:
            return None

    # ---- what the device says
    def on_device(self, message):
        handle = self.DEVICE.get(message.get("cmd"))
        if handle:
            handle(self, message)

    def on_action(self, message):
        name = str(message.get("name", ""))
        if name.startswith("x") and name[1:].isdigit():
            self.start(self.run_action(int(name[1:])))
        else:
            do_action(name)

    def on_control(self, message):
        """Stop, or a message. Only the paired device reaches this: nothing on the local port can queue one."""
        self.sessions.setdefault(str(message.get("sid", "")), Session()).want(message)

    def on_dirty(self, message):
        self.dirty = True

    def on_synced(self, message):
        settle(self.answer, (message["cmd"], message.get("name")), message)

    def on_app_ok(self, message):
        settle(self.pushed, message.get("name"), message)

    def on_decision(self, message):
        future, _ = self.pending.get(message.get("id"), (None, None))
        if future and not future.done():
            future.set_result(message)

    DEVICE = {  # by the message's "cmd"
        "action": on_action,
        "seek": lambda self, message: self.start(seek(message.get("to"))),
        "mode": lambda self, message: self.start(self.change_mode(message.get("what"))),
        "halt": on_control,
        "steer": on_control,
        "changes": lambda self, message: self.start(self.show_project(str(message.get("sid", "")))),
        "copy": lambda self, message: self.start(self.use_project(message)),
        "open": lambda self, message: self.start(self.use_project(message)),
        "find": lambda self, message: self.start(self.find_town(str(message.get("name", ""))[:40])),
        "play": lambda self, message: self.play_mode(bool(message.get("on"))),
        "dirty": on_dirty,
        "sync": on_synced,
        "md": on_synced,
        "md_ok": on_synced,
        "app_ok": on_app_ok,
        "text": lambda self, message: to_clipboard(str(message.get("text", ""))[:200]),
        "permission": on_decision,
        "busy": on_decision,
    }

    async def run_action(self, index):
        """One of your own actions. A key press or an app only speaks up if it could not be done."""
        actions = load_actions()
        if index >= len(actions):
            return
        action = actions[index]
        print("running", action["label"])
        app = "Deck"
        if "open" in action:
            said = await asyncio.to_thread(open_app, str(action["open"])[:200])
        elif "run" in action:
            app, said = "Action", await asyncio.to_thread(run_custom, action)
        else:
            said = await asyncio.to_thread(send_keys, action)
        if said or app == "Action":
            await self.send({"cmd": "note", "app": app, "title": action["label"][:40], "body": said})

    async def show_project(self, sid):
        """What a session changed, the steps it took and the last commits."""
        session = self.sessions.get(sid) or Session()
        folder = session.folder
        found = await asyncio.to_thread(git_changes, folder) if folder else {"error": "Wait for its next step"}
        found["flow"] = flow_list(session.steps, found.pop("all", {}))
        if folder:
            found["log"] = await asyncio.to_thread(git_log, folder)
        await self.send(fitted({"cmd": "changes", "sid": sid, **found}))

    async def use_project(self, message):
        """Copy a session's last reply here, or open its project."""
        what, sid = message["cmd"], str(message.get("sid", ""))
        session = self.sessions.get(sid) or Session()
        problem = ""
        if what == "open":
            problem = (
                await asyncio.to_thread(open_project, session.folder) if session.folder else "Wait for its next step"
            )
        elif not session.reply:
            problem = "Nothing to copy yet"
        elif not await asyncio.to_thread(to_clipboard, session.reply):
            problem = "Could not copy"
        await self.send({"cmd": "did", "sid": sid, "what": what, "host": HOST, "problem": problem or ""})

    async def find_town(self, name):
        """Owly was given a town to look up. Keep it, so the weather follows from now on, and say if it is not found."""
        try:
            place = await asyncio.to_thread(find_place, name)
            problem = "" if place else "Not found"
        except (OSError, ValueError):
            problem = "No internet"
        if problem:
            await self.send({"cmd": "did", "what": "place", "host": HOST, "problem": problem})
            return
        await asyncio.to_thread(PLACE_FILE.parent.mkdir, parents=True, exist_ok=True)
        await asyncio.to_thread(PLACE_FILE.write_text, json.dumps(place))
        await self.send(place_message(place))
        try:
            message = await asyncio.to_thread(fetch_weather, place)
        except (OSError, ValueError):
            return
        if message:
            await self.keep(("weather", ""), message)

    async def change_mode(self, what):
        """Shuffle or repeat, then say how it went, and show the new setting at once."""
        problem = await advance(what)
        if problem:
            await self.send({"cmd": "did", "what": "mode", "host": HOST, "problem": problem})
        elif self.nudge:
            await asyncio.sleep(0.4)  # the player takes a moment to say it changed
            self.nudge.set()

    def play_mode(self, on):
        """Owly says when it starts and stops being a controller."""
        if on and not self.game_watch:
            self.game_watch = self.start(watch.games(self))
        elif not on and self.game_watch:
            self.game_watch.cancel()
            self.game_watch = None


def settle(awaited, what, message):
    """Hand the device's answer to whoever waits for just that. awaited: (what, future) or None."""
    if awaited and awaited[0] == what and not awaited[1].done():
        awaited[1].set_result(message)


def run_daemon(args):
    try:
        replaced = asyncio.run(Daemon().main(args.serial))
    except KeyboardInterrupt:
        return
    if replaced:
        start_again()
