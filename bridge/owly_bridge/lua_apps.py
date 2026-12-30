# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Putting a Lua app on Owly, through the bridge or over Wi-Fi."""

import getpass
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

from owly_bridge.client import to_daemon

APP_LIMIT = 24 * 1024  # what Owly takes for one app


def web_call(host, pin, path, query, body=None):
    """One call to the web page Owly serves. Returns the reply, or raises ValueError."""
    address = f"http://{host}/api/{path}?{urllib.parse.urlencode(query)}"
    request = urllib.request.Request(address, data=body, headers={"X-Pin": pin, "Content-Type": "text/plain"})
    try:
        with urllib.request.urlopen(request, timeout=10) as reply:
            return reply.read().decode("utf-8", "replace")
    except urllib.error.HTTPError as error:
        said = error.read().decode("utf-8", "replace")
        raise ValueError("Wrong PIN" if error.code in (401, 403) else said or f"Error {error.code}") from None
    except OSError as error:
        raise ValueError(f"Cannot reach {host}: {getattr(error, 'reason', error)}") from None


def send_app(name, text, host="", pin=""):
    """Put an app on Owly and run it, over Wi-Fi if a host is given. "" or what went wrong."""
    if not host:
        reply = to_daemon({"cmd": "app", "name": name, "text": text}, wait=12)
        return "The bridge is not running: owly.py run" if reply is None else reply.get("error") or ""
    query = {"name": name, "app": 1}
    try:
        said = web_call(host, pin, "script", query, text.encode("utf-8"))
        if said != "ok":
            return said  # saved, but it has a mistake
        web_call(host, pin, "run", query, b"")
    except ValueError as error:
        return str(error)
    return ""


def web_pin(args):
    """The PIN Owly shows on its Wi-Fi screen. Asked for, so it stays out of your shell history."""
    if not args.host:
        return ""
    return args.pin or os.environ.get("OWLY_PIN") or getpass.getpass("PIN shown on Owly: ")


def run_add(args):
    """Add an app someone else wrote: show it first, send it only if you agree."""
    source = args.source
    try:
        if source.startswith("https://"):
            with urllib.request.urlopen(source, timeout=15) as reply:
                data = reply.read(APP_LIMIT + 1)
            name = urllib.parse.unquote(source.split("?")[0].rstrip("/").rsplit("/", 1)[-1])
        elif "://" in source:
            sys.exit("Only https:// addresses or files on this computer")
        else:
            data, name = Path(source).read_bytes()[: APP_LIMIT + 1], Path(source).name
        text = data.decode("utf-8")
    except (OSError, ValueError) as error:
        sys.exit(f"Could not read it: {error}")
    if not re.fullmatch(r"[\w][\w \-]{0,40}\.lua", name):
        sys.exit("The file name must be letters and numbers, ending in .lua")
    if len(data) > APP_LIMIT:
        sys.exit("Too long: apps are limited to 24 KB")
    print("".join(c for c in text if c.isprintable() or c in "\n\t"))  # no terminal tricks
    uses = sorted(set(re.findall(r"\b(action|clipboard|get|post|write|media)\b", text)))
    print(f"---\n{name}" + (f" mentions: {', '.join(uses)}. These reach outside the app." if uses else ""))
    if input("An app can do what Owly can do. Add it? [y/N] ").strip().lower() != "y":
        sys.exit("Not added")
    problem = send_app(name, text, args.host, web_pin(args))
    if problem:
        sys.exit(problem)
    print(f"{name} is on Owly")


def run_watch(args):
    """Run an app on Owly, and again each time the file is saved."""
    path = Path(args.file)
    if path.suffix != ".lua":
        sys.exit("The file name must end in .lua")
    if not args.once:
        print(f"Save {path.name} and Owly runs it. Ctrl-C stops watching.")
    seen, pin = None, web_pin(args)
    try:
        while True:
            try:
                stamp = path.stat().st_mtime_ns
                text = path.read_text(encoding="utf-8") if stamp != seen else None
            except (OSError, ValueError) as error:  # an editor replacing the file as it saves
                if args.once:
                    sys.exit(str(error))
                time.sleep(0.3)
                continue
            if text is not None:
                seen = stamp
                problem = send_app(path.name, text, args.host, pin)
                print(time.strftime("%H:%M:%S"), problem or "running on Owly", flush=True)
                if args.once:
                    sys.exit(1 if problem else 0)
            time.sleep(0.3)
    except KeyboardInterrupt:
        pass
