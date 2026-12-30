# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""An MCP server, so that any AI app can put a message, a question or a small app on Owly."""

import json
import re
import sys
import uuid

from owly_bridge.client import daemon_up, to_daemon
from owly_bridge.lua_apps import APP_LIMIT, send_app
from owly_bridge.system import HOST

MCP_APP = (
    "A Lua app for a 320x210 touch screen. Loop: owly.cls(colour), draw, owly.flip(). Calls: "
    "owly.disc(x,y,r,colour), circle(x,y,r,colour), fill(x,y,w,h,colour,round), line(x1,y1,x2,y2,colour,width), "
    "text(x,y,text,colour,size,centred), tilt() -> x,y,z, touch() -> x,y, tapped(), tone(hz,ms), buzz(ms), "
    "light(0xRRGGBB,ms), wait(ms). Colours are 0xRRGGBB. The owner leaves with the left circle."
)


def mcp_tool(tool, about, /, **fields):
    return {
        "name": tool,
        "description": about,
        "inputSchema": {
            "type": "object",
            "properties": {k: {"type": "string", "description": v} for k, v in fields.items()},
            "required": list(fields),
        },
    }


MCP_TOOLS = [
    mcp_tool(
        "owl_notify",
        "Put a short message on the owner's Owly, a desk pet with a screen.",
        title="Up to 40 characters",
        body="Up to 160 characters",
    ),
    mcp_tool(
        "owl_ask",
        "Ask the owner a yes or no question on Owly and wait up to 60 seconds. Owly shows "
        "'Allow <action>?' with the detail under it.",
        action="One or two words",
        detail="What exactly, briefly",
    ),
    mcp_tool(
        "owl_run_app",
        "Write an app and run it on Owly: a game, an animation, a reminder. " + MCP_APP,
        name="Short name, letters and digits",
        code="The whole Lua program",
    ),
]


def mcp_call(name, given, who="mcp"):
    """Carries out one tool. Returns what to tell the model; raises ValueError with why it could not."""
    if name not in [tool["name"] for tool in MCP_TOOLS]:
        raise ValueError(f"There is no tool {name}")
    if not daemon_up():
        raise ValueError("The Owly bridge is not running on this computer: start it with owly.py run")

    def text(key, limit):
        return str(given.get(key, ""))[:limit]

    if name == "owl_notify":
        to_daemon(
            {
                "cmd": "note",
                "app": "AI" if who == "mcp" else who.title(),
                "title": text("title", 40),
                "body": text("body", 160),
            }
        )
        return "Sent. Owly shows it if it is connected."
    if name == "owl_ask":
        reply = to_daemon(
            {
                "cmd": "ask",
                "id": uuid.uuid4().hex[:12],
                "agent": who,
                "host": HOST,
                "tool": text("action", 20),
                "hint": text("detail", 120),
                "wait": 60,
            },
            wait=60,
        )
        return {"once": "yes", "deny": "no"}.get((reply or {}).get("decision"), "no answer")
    code = str(given.get("code", ""))
    if not code.strip() or len(code.encode("utf-8")) > APP_LIMIT:
        raise ValueError("The program is empty or over 24 KB")
    # its own prefix, so that it can never replace an app the owner wrote
    app = who + "-" + (re.sub(r"[^A-Za-z0-9_-]", "", text("name", 20)) or "app") + ".lua"
    problem = send_app(app, code)
    if problem:
        raise ValueError(problem)
    return f"{app} is running on Owly."


def mcp_reply(request):
    """The answer to one JSON-RPC request, or None for a notification."""
    method, params = request.get("method"), request.get("params") or {}
    if "id" not in request:
        return None
    answer = {"jsonrpc": "2.0", "id": request["id"]}
    if method == "initialize":
        answer["result"] = {
            "protocolVersion": params.get("protocolVersion", "2025-06-18"),
            "capabilities": {"tools": {}},
            "serverInfo": {"name": "owly", "version": "1"},
        }
    elif method == "tools/list":
        answer["result"] = {"tools": MCP_TOOLS}
    elif method == "tools/call":
        try:
            said, failed = mcp_call(params.get("name"), params.get("arguments") or {}), False
        except ValueError as error:
            said, failed = str(error), True
        answer["result"] = {"content": [{"type": "text", "text": said}], "isError": failed}
    elif method == "ping":
        answer["result"] = {}
    else:
        answer["error"] = {"code": -32601, "message": "Method not found"}
    return answer


def run_mcp(_args):
    """Serves MCP on standard input and output: one JSON message a line."""
    for line in sys.stdin.buffer:
        try:
            answer = mcp_reply(json.loads(line.decode("utf-8", "replace")))
        except (ValueError, AttributeError):
            continue
        if answer:
            sys.stdout.write(json.dumps(answer) + "\n")  # ASCII only, so no code page can spoil it
            sys.stdout.flush()
