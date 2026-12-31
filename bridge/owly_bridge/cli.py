# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Owly bridge: connects the AI agents on this computer (macOS, Windows, Linux) to Owly.
Made by Sumit (vilaksh01), https://github.com/vilaksh01/Owly-Bot

  owly.py run                      keep the Bluetooth link open (leave it running)
  owly.py autostart                start "run" automatically when you log in
  owly.py notify --app CI --title "Build" --body "passed"   put a message in the inbox
  owly.py install claude|codex     add hooks to that agent's settings
  owly.py send --agent x --state waiting --msg "..."     anything can report
  owly.py wrap --agent aider -- aider                    wrap any command-line agent

Only "run" needs the bleak package. The hook commands use the standard library.
"""

import argparse
import importlib

from owly_bridge.system import HOST


def parser():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument(
        "--version",
        action="version",
        version="Owly bridge, made by Sumit (vilaksh01): https://github.com/vilaksh01/Owly-Bot",
    )
    sub = p.add_subparsers(dest="do", required=True)

    def command(name, run, **about):  # run: the module and the function that carries it out
        s = sub.add_parser(name, **about)
        s.set_defaults(run=run)
        return s

    s = command("run", "service.daemon:run_daemon")
    s.add_argument("--serial", metavar="PORT", help="use the USB cable instead of Bluetooth")

    s = command("autostart", "autostart:run_autostart")
    s.add_argument("--remove", action="store_true")

    s = command("device", "choice:run_device", help="which Owly this computer talks to")
    s.add_argument("code", nargs="?", help='the four characters after "Owly" in its name')
    s.add_argument("--forget", action="store_true")

    s = command("notes", "notes:run_notes", help="keep Owly's notes and to-do list in a folder")
    s.add_argument("folder", nargs="?", help="for example a folder inside your Obsidian vault")
    s.add_argument("--off", action="store_true")

    s = command("place", "place:run_place", help="where you are, for the weather and the map on Owly")
    s.add_argument("name", nargs="*", help="a town or city; with --here, what to call this place")
    s.add_argument("--here", action="store_true", help="ask this computer's own location service")
    s.add_argument("--follow", action="store_true", help="with --here: keep following this computer as it moves")
    s.add_argument("--off", action="store_true")

    s = command("notify", "client:run_notify")
    s.add_argument("--app", default=HOST)
    s.add_argument("--title", required=True)
    s.add_argument("--body", default="")

    s = command("hook", "agents.hooks:run_hook")
    s.add_argument("agent", choices=["claude", "codex"])
    s.add_argument("--account")
    s.add_argument("--wait", type=int, default=30)

    s = command("statusline", "agents.statusline:run_statusline")
    s.add_argument("--account")
    s.add_argument("--wrap", metavar="COMMAND")

    command("mcp", "mcp:run_mcp", help="let an AI app play with Owly: an MCP server on standard input and output")
    s = command("muse", "muse:run_muse", help="make Owly a gadget of your own Muse (Linux, with Meta's client)")
    s.add_argument("--token", action="store_true", help="type in your own SDK token, and keep it on this computer")
    s.add_argument("--pair", action="store_true", help="pair again")
    command("doctor", "doctor:run_doctor", help="check the bridge, the device and the hooks, and say how to fix each")

    s = command("update", "update:run_update", help="install the newest bridge now; it also looks once a day by itself")
    s.add_argument("--off", action="store_true", help="do not look by itself")
    s.add_argument("--on", action="store_true", help="look by itself again")

    s = command("install", "agents.install:run_install")
    s.add_argument("agent", choices=["claude", "codex"])
    s.add_argument("--account", help="fixed label; by default Claude's signed-in name is used")
    s.add_argument("--config-dir", help="for extra accounts kept in separate config folders")
    s.add_argument(
        "--wait", type=int, default=30, help="seconds to wait for Approve/Deny on the device; 0 turns it off"
    )
    s.add_argument("--uninstall", action="store_true")

    s = command("send", "agents.report:run_send")
    s.add_argument("--agent", required=True)
    s.add_argument("--account")
    s.add_argument("--state", choices=["running", "waiting", "done", "idle", "gone"], default="waiting")
    s.add_argument("--msg", default="")
    s.add_argument("--sid", help="tell apart two tasks of one agent")

    s = command("watch", "lua_apps:run_watch", help="run a Lua app on Owly each time you save it")
    s.add_argument("file")
    s.add_argument("--once", action="store_true", help="send it once and stop")
    s.add_argument("--host", default="", help="send over Wi-Fi to this address, such as owly-3a7f.local")
    s.add_argument("--pin", default="", help="the PIN on Owly's Wi-Fi screen (or set OWLY_PIN)")
    s = command("add", "lua_apps:run_add", help="add an app from a file or an https address, after showing it")
    s.add_argument("source")
    s.add_argument("--host", default="", help="send over Wi-Fi instead of through the bridge")
    s.add_argument("--pin", default="")

    s = command("game", "desk.games:run_game", help="name the game you are about to play in Play mode")
    s.add_argument("name")
    s.add_argument("--ai", action="store_true", help="ask Claude which control suits it")

    s = command("wrap", "agents.report:run_wrap")
    s.add_argument("--agent", required=True)
    s.add_argument("--account")
    s.add_argument("command", nargs=argparse.REMAINDER)
    return p


def main():
    args = parser().parse_args()
    module, name = args.run.split(":")
    # Only what this command needs is loaded: a hook runs on every step of a session.
    getattr(importlib.import_module("owly_bridge." + module), name)(args)
