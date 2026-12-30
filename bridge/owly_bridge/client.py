# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""How everything else on this computer talks to the bridge that is running: one line of JSON to a local port."""

import json
import os
import socket

PORT = int(os.environ.get("OWLY_PORT", "47800"))


def to_daemon(message, wait=0.0):
    """Send one message to the local daemon. Returns its reply, or None. Never raises."""
    try:
        with socket.create_connection(("127.0.0.1", PORT), timeout=0.5) as s:
            s.sendall((json.dumps(message) + "\n").encode())
            s.settimeout(wait + 2)
            reply = s.makefile().readline()
        return json.loads(reply) if reply else None
    except (OSError, ValueError):
        return None


def daemon_up():
    """Is the bridge listening on this computer?"""
    try:
        socket.create_connection(("127.0.0.1", PORT), timeout=0.3).close()
        return True
    except OSError:
        return False


def run_notify(args):
    to_daemon({"cmd": "note", "app": args.app[:12], "title": args.title[:40], "body": args.body[:160]})
