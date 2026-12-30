# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""One agent session, from its first hook to its last."""

import time

from owly_bridge.agents.flow import add_step
from owly_bridge.text import one_line

BUSY = ("running", "waiting")
CONTROL_LIFE = 15 * 60  # seconds a stop or message waits for the session to take it


class Session:
    def __init__(self):
        self.last = None  # (when, message): how it was last, for the next connection
        self.began = None  # when its present piece of work began, and ended
        self.ended = None
        self.meta = {}  # model and context, which arrive apart from the rest
        self.wanted = {}  # a stop or a message from the device, waiting to be collected
        self.tasks = {}  # {task id: done}
        self.steps = []  # what it did, oldest first
        self.folder = ""  # the project it works in
        self.transcript = ""  # its transcript file, to notice an interrupt
        self.reply = ""  # the last thing it said, in full
        self.said = ""  # the last thing it wrote between steps

    def learn(self, message):
        """Keep what the hooks tell only this computer."""
        self.folder = str(message.get("cwd") or self.folder)
        self.transcript = str(message.get("tp") or self.transcript)
        self.reply = str(message.get("full") or self.reply)
        said = message.get("said")
        if said and said != self.said:
            self.said = said
            add_step(self.steps, "say", said)
        if message.get("made"):
            add_step(self.steps, *message["made"])

    def count_tasks(self, message):
        """Turn the events that create and complete Claude's tasks into a count, in the message itself."""
        step = message.pop("step", None)
        if message.get("event") == "UserPromptSubmit" and all(self.tasks.values()):
            self.tasks = {}  # that list is finished: the next starts from nothing
        if not step:
            return
        finished = message.get("event") == "TaskCompleted"
        self.tasks[step.get("id")] = finished or self.tasks.get(step.get("id"), False)
        message["todo"] = {
            "done": sum(self.tasks.values()),
            "of": len(self.tasks),
            "now": "" if finished else step.get("name", ""),
        }

    def update(self, wire):
        """How it is now. Its clock starts with a new piece of work and stops when that ends."""
        now, before = time.time(), self.last[1] if self.last else {}
        after = {k: v for k, v in {**before, **wire}.items() if k != "heard"}
        was_busy, busy = before.get("state") in BUSY, after.get("state") in BUSY
        if busy and (after.get("task") != before.get("task") or not was_busy or not self.began):
            self.began, self.ended = now, None
        elif was_busy and not busy:
            self.ended = now
        self.last = (now, after)

    def replay(self, now):
        """What to say about it to a device that has just connected, or None."""
        if not self.last:
            return None
        message = dict(self.last[1])
        if self.began:
            message["ran"] = int((self.ended or now) - self.began)
        if not self.wanted:
            message["heard"] = True  # nothing of yours is still waiting here
        return message

    def want(self, message):
        """The device asks it to stop, or has a message for it."""
        self.wanted["at"] = time.time()
        if message.get("cmd") == "halt":
            self.wanted.pop("say", None)
            self.wanted["halt"] = True
        else:
            text = one_line(message.get("text"), 200)
            if text:
                self.wanted["say"] = text

    def collect(self, event):
        """What the hook that is asking should do. Each request is handed over once."""
        wanted = self.wanted
        if not wanted:
            return {}
        if time.time() - wanted["at"] > CONTROL_LIFE or event in ("UserPromptSubmit", "SessionEnd"):
            self.wanted = {}  # stale, or you have taken over at the computer
            return {}
        if event == "Stop":  # it is stopping anyway, which also satisfies a stop
            self.wanted = {}
            return {"say": wanted["say"]} if "say" in wanted else {"halt": True}
        reply = {}
        if wanted.pop("halt", False):
            reply = {"halt": True}
        elif event == "PostToolUse" and "say" in wanted:
            reply = {"say": wanted.pop("say")}
        if "say" not in wanted and "halt" not in wanted:
            self.wanted = {}
        return reply
