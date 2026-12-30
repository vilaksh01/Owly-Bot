# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""A made-up day for the pictures: two messages, a song and two agents."""

import time


def busy(owly):
    owly.send(cmd="note", app="Mail", title="Build passed", body="main is green again after the last fix.")
    owly.send(cmd="note", app="Calendar", title="Stand-up at 10:00", body="Daily, 15 minutes.")
    owly.say("music Night Drive")  # the console's test song: it is not counted in the music history
    owly.send(
        cmd="agent",
        sid="demo-1",
        agent="claude",
        host="laptop",
        state="running",
        proj="owly",
        task="Add swipe to clear",
        msg="Editing ui.cpp",
        todo={"done": 2, "total": 4, "now": "Test on the device"},
    )
    owly.send(
        cmd="agent",
        sid="demo-2",
        agent="codex",
        host="desktop",
        state="waiting",
        proj="site",
        task="Write the release notes",
        msg="Needs you",
    )
    time.sleep(8)  # let the pop-ups go
