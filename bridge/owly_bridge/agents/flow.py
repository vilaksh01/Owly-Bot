# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The flow: the steps a session took, merged so that a small screen can hold them."""

import os
import time

from owly_bridge.agents.report import activity
from owly_bridge.text import ago, one_line


def flow_step(tool, tool_input):
    """[kind, name] for one step of the chain the device draws, or None for one not worth showing."""
    name = os.path.basename(str(tool_input.get("file_path") or tool_input.get("notebook_path") or ""))
    if tool == "Read":
        return ["read", name]
    if tool in ("Edit", "Write", "NotebookEdit"):
        return ["edit", name]
    if tool == "Bash":
        return ["run", activity(tool, tool_input)]
    if tool in ("Grep", "Glob"):
        return ["search", str(tool_input.get("pattern") or "")[:30]]
    if tool in ("WebFetch", "WebSearch"):
        return ["web", str(tool_input.get("query") or tool_input.get("url") or "")[:40]]
    if tool in ("Agent", "Task"):
        return ["helper", str(tool_input.get("description") or "")[:40]]
    return None


def add_step(steps, kind, name, now=None):
    """Add to the chain (oldest first), joining what belongs together."""
    now = now or time.time()
    last = steps[-1] if steps else None
    if last and last["kind"] == kind and (kind in ("read", "search", "web") or name in last["names"]):
        if name and name not in last["names"]:
            last["names"].append(name)
        last["times"] += 1
        last["at"] = now
    else:
        steps.append({"kind": kind, "names": [name] if name else [], "times": 1, "at": now})
    del steps[:-60]


WORDS = ("ask", "say", "done", "wait")  # steps that are sentences: tap one to read it all


def step_words(step, lines):
    """The title and the detail of one step. lines: {file name: (added, removed)}."""
    kind, names = step["kind"], step["names"]
    first = names[0] if names else ""
    times = f"{step['times']} times" if step["times"] > 1 else ""
    if kind == "read":
        return (f"Read {first}", "") if len(names) == 1 else (f"Read {len(names)} files", ", ".join(names))
    if kind == "edit":
        plus, minus = lines.get(first, (0, 0))
        return f"Edited {first}", " \u00b7 ".join(filter(None, [times, f"+{plus} -{minus}" if plus or minus else ""]))
    if kind == "run":
        return first or "Ran a command", times
    if kind == "search":
        return "Searched", ", ".join(names)
    titles = {
        "web": "Looked on the web",
        "helper": "Sent a helper",
        "ask": "Prompt",
        "say": "Reply",
        "done": "Finished",
        "wait": "Needed input",
    }
    return titles.get(kind, kind), first


def flow_list(steps, lines=None, now=None, most=14):
    """Newest first: [kind, title, detail, how long ago]. lines: {path: (added, removed)} from git."""
    now = now or time.time()
    lines = {path.rpartition("/")[2]: counts for path, counts in (lines or {}).items()}
    out, full = [], set()
    for step in reversed(steps[-most:]):
        kind = step["kind"]
        title, detail = step_words(step, lines)
        room = 200 if kind in WORDS and kind not in full else 60
        full.add(kind)
        out.append([kind, one_line(title, 70), one_line(detail, room), ago(now - step["at"])])
    return out
