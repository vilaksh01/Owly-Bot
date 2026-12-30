# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A message as the device reads it: one line of JSON, no longer than it can take."""

import json

MAX_LINE = 5500  # the device drops a line of 6000 bytes or more
APP_PART = 1800  # characters of an app in one line, escaped or not


def wire_line(message):
    """A message as the device reads it. Text stays UTF-8: escaped, most scripts grow sixfold."""
    text = json.dumps(message, separators=(",", ":"), ensure_ascii=False)
    return (text + "\n").encode("utf-8", "replace")


def fitted(message):
    """The same answer with its oldest entries left off until the device can take it."""
    for key, least in (("flow", 3), ("log", 2), ("list", 1), ("flow", 0), ("log", 0)):
        while len(wire_line(message)) > MAX_LINE and len(message.get(key) or []) > least:
            message = {**message, key: message[key][:-1]}
    return message
