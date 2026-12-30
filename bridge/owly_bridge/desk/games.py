# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Play mode: naming the game, so that Owly can show the control that suits it."""

import subprocess

from owly_bridge.client import to_daemon

OBJECTS = ["wheel", "board", "paddle", "cue", "runner", "plane"]
GAME_WORDS = (
    "skate",
    "snowboard",
    "surf",
    "temple run",
    "dino",
    "tennis",
    "ping pong",
    "badminton",
    "cricket",
    "golf",
    "snooker",
    "pool",
    "billiard",
    "carrom",
    "racing",
    "asphalt",
    "kart",
    "forza",
    "moto",
    "need for speed",
    "flight",
    "plane",
)


def run_game(args):
    """Tell Owly which game you are playing; --ai asks Claude once which control suits it."""
    message = {"cmd": "game", "name": args.name[:28]}
    if args.ai:
        question = (
            f"Which one motion control fits the video game {args.name!r} best? "
            f"Answer with exactly one word from: {', '.join(OBJECTS)}."
        )
        try:
            answer = subprocess.run(
                ["claude", "-p", question], capture_output=True, text=True, timeout=60, check=False
            ).stdout.lower()
            found = [i for i, word in enumerate(OBJECTS) if word in answer]
            if len(found) == 1:
                message["object"] = found[0]
                print("Claude suggests:", OBJECTS[found[0]])
        except (OSError, subprocess.SubprocessError) as error:
            print("could not ask Claude:", error)
    to_daemon(message)
