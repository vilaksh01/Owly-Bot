#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Tests a real Owly for a release, and writes down what was tried in docs/records.

    python3 tools/record.py                          the tests that press it, 20 starts, and 4 hours of use
    python3 tools/record.py --starts 2 --hours 0.02  a short one, to try this program

It needs an Owly on USB that is paired with this computer, and pyserial. Stop the bridge first: a bridge of this commit
is run instead. Leave the cable in: without it there is no record. The hours go by turns: ten minutes of opening pages,
then ten minutes left alone, so that it also falls asleep and wakes. A record is written when something failed too, and
the program then ends with an error.
"""

import argparse
import datetime
import os
import re
import statistics
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager
from dataclasses import dataclass, field
from pathlib import Path

from device import Device

ROOT = Path(__file__).resolve().parent.parent
RECORDS = ROOT / "docs/records"
SUITES = {"Agents, from Claude Code's hooks to the screen": "test_agents.py", "Lua scripts": "test_scripts.py"}
PAGES = (
    0,
    1,
    2,
    3,
    4,
    6,
    8,
    9,
    10,
    11,
    12,
    15,
    16,
    17,
    18,
    19,
    20,
    21,
    22,
)  # not Wi-Fi and Recorder: they switch things on
TURN = 600  # seconds of use, then as many of rest
ANSWERS_IN, LINKS_IN = 15, 60  # seconds after a start
LOSS = 4096  # bytes of internal memory that may be gone at the end of the hours: more is a leak
OURS = ("loopTask", "ble-worker", "lua", "rec")
# Bytes of stack a task may not come below. The libraries' own are small to begin with: ipc0 has 1 KB in all.
STACK, LIBRARY_STACK = 1024, 256


@dataclass
class Result:
    what: str
    passed: bool
    said: str


@dataclass
class Seen:
    """What was read from the device while it was in use."""

    free: list = field(default_factory=list)  # internal memory, a figure for each round of pages
    largest: list = field(default_factory=list)
    stacks: dict = field(default_factory=dict)  # the least each task has had left
    unlinked: int = 0  # rounds that found no bridge connected
    rounds: int = 0


def memory(lines):
    """(free, largest block) of internal memory, from what `mem` prints, or None."""
    found = re.search(r"mem: internal (\d+) free, (\d+) largest", "\n".join(lines))
    return (int(found[1]), int(found[2])) if found else None


def stacks(lines):
    """{task: bytes left} from what `tasks` prints."""
    return {name: int(left) for name, left in re.findall(r"^(\S+) .* (\d+) B$", "\n".join(lines), re.MULTILINE)}


def suite(name):
    done = subprocess.run(
        [sys.executable, "-m", "unittest", "discover", "-s", "test/device", "-p", name],
        cwd=ROOT,
        capture_output=True,
        text=True,
        stdin=subprocess.DEVNULL,
        check=False,
    )
    ran = re.search(r"^Ran (\d+) tests?", done.stderr, re.MULTILINE)
    if done.returncode:
        print(done.stderr[-3000:])
        failed = re.findall(r"^(?:FAIL|ERROR): (\w+)", done.stderr, re.MULTILINE)
        return False, "failed: " + ", ".join(failed)
    return bool(ran and int(ran[1])), f"{ran[1] if ran else 0} tests"


@contextmanager
def bridge():
    """The bridge of this commit."""
    venv = ROOT / "bridge/.venv/bin/python"
    program = [str(venv if venv.exists() else sys.executable), "-u", str(ROOT / "bridge/owly.py"), "run"]
    with tempfile.TemporaryFile() as log:
        env = {**os.environ, "OWLY_PORT": "47801"}  # so that the agents in use here do not reach it
        running = subprocess.Popen(program, stdin=subprocess.DEVNULL, stdout=log, stderr=log, env=env)
        try:
            time.sleep(2)
            if running.poll() is not None:
                log.seek(0)
                sys.exit("the bridge did not start: " + log.read().decode("utf-8", "replace")[-500:])
            yield
        finally:
            running.terminate()
            running.wait()


def restarted(owly):
    """Restart it. (why it says it started, seconds until it answered or None, what it calls its build)."""
    began, why, build = time.monotonic(), "nothing", ""
    owly.restart()
    while time.monotonic() - began < ANSWERS_IN:
        line = owly.line()
        if re.fullmatch(r"boot: [a-z][a-z ]+", line) and not line.startswith("boot: slot"):
            why = line[6:]
        elif " build " in line or line.startswith("Official release "):
            build = line
        elif line.endswith(" ready") and build:
            break
    else:
        return why, None, build
    answered = time.monotonic() - began if memory(owly.say("mem", 3, "mem:")) else None
    owly.faults = [fault for fault in owly.faults if "POWERON_RESET" not in fault]  # the restart that was asked for
    return why, answered, build


def starts(owly, count):
    """Restart it so many times. (the result, its build)."""
    took, linked, wrong, build = [], [], [], ""
    for i in range(count):
        why, answered, build = restarted(owly)
        began = time.monotonic()
        if why != "power on" or answered is None:
            wrong.append(f"start {i + 1}: {why}, " + ("no answer" if answered is None else f"{answered:.0f} s"))
            continue
        took.append(answered)
        if owly.linked(LINKS_IN):
            linked.append(answered + time.monotonic() - began)
        else:
            wrong.append(f"start {i + 1}: no computer connected")
        print(f"start {i + 1} of {count}: answers after {answered:.1f} s", flush=True)
    said = [f"{count} starts"]
    if took:
        said.append(f"answers after {statistics.median(took):.1f} s, at most {max(took):.1f} s")
    if linked:
        said.append(f"computer connected after {statistics.median(linked):.0f} s, at most {max(linked):.0f} s")
    wrong += owly.faults
    return Result("Starting", not wrong, "; ".join(said + wrong)), build


def one_round(owly, seen):
    """Open every page, then read what is left."""
    for page in PAGES:
        owly.page(page, 5)
    owly.page(0, 3)
    left = memory(owly.say("mem", 3, "mem:"))
    if left:
        seen.free.append(left[0])
        seen.largest.append(left[1])
    for task, bytes_ in stacks(owly.say("tasks", 1)).items():
        seen.stacks[task] = min(bytes_, seen.stacks.get(task, bytes_))
    seen.rounds += 1
    seen.unlinked += not any("bridge=1" in line for line in owly.say("who", 1))
    print(f"round {seen.rounds}: {left}", flush=True)


def use(owly, seconds):
    seen, end = Seen(), time.monotonic() + seconds
    while time.monotonic() < end:
        turn = min(end, time.monotonic() + TURN)
        while time.monotonic() < turn:
            one_round(owly, seen)
        rest = min(end, time.monotonic() + TURN)
        while time.monotonic() < rest:
            owly.line()  # so that a fault is seen as it happens
    one_round(owly, seen)  # after the last rest
    return seen


def judged(seen, faults, seconds):
    """The results of the hours of use."""
    part = max(1, len(seen.free) // 4)
    lost = int(statistics.median(seen.free[:part]) - statistics.median(seen.free[-part:])) if seen.free else 0
    tight = [task for task, left in seen.stacks.items() if left < (STACK if task in OURS else LIBRARY_STACK)]
    least = [f"{task} {left}" for task, left in sorted(seen.stacks.items(), key=lambda row: row[1])]
    ours = f"{seen.rounds} rounds of {len(PAGES)} pages in {seconds / 3600:.1f} hours"
    return [
        Result("Use", not faults, "; ".join([ours, *(faults or ["no crash and no restart"])])),
        Result(
            "Memory",
            len(seen.free) == seen.rounds and lost <= LOSS,
            f"at least {min(seen.free, default=0) / 1024:.0f} KB of internal memory free, the largest piece at least "
            f"{min(seen.largest, default=0) / 1024:.0f} KB; {lost / 1024:+.1f} KB used at the end over the beginning",
        ),
        Result("Stacks", bool(least) and not tight, "bytes never used: " + (", ".join(least) or "not read")),
        Result(
            "Connection",
            not seen.unlinked,
            f"computer connected in {seen.rounds - seen.unlinked} of {seen.rounds} rounds",
        ),
    ]


def page(version, build, day, computer, results):
    rows = [f"| {result.what} | {'passed' if result.passed else '**failed**'} | {result.said} |" for result in results]
    return "\n".join(
        [
            f"# Owly {version}, {day}",
            "",
            f"- Firmware: {build}",
            "- Board: M5Stack Core2, on USB power",
            f"- Computer: {computer}",
            "",
            "| What | Result | Details |",
            "|---|---|---|",
            *rows,
            "",
            "Written by `tools/record.py`. A start is a reset over USB. Not tried here: the battery,",
            "an iPhone's messages, calls and music, and Play as a mouse or a game pad.",
            "",
        ]
    )


def computer():
    if sys.platform == "darwin":
        return "macOS " + subprocess.check_output(["sw_vers", "-productVersion"], text=True).strip()
    return "Windows" if os.name == "nt" else "Linux"


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("--starts", type=int, default=20)
    args.add_argument("--hours", type=float, default=4)
    args.add_argument("--no-suites", action="store_true", help="leave out the tests that press it")
    args.add_argument("--out", type=Path, default=RECORDS, help="another folder for the record")
    asked = args.parse_args()
    commit = subprocess.check_output(["git", "rev-parse", "--short=8", "HEAD"], cwd=ROOT, text=True).strip()
    version = re.search(r'OWLY_VERSION "([^"]+)"', (ROOT / "firmware/src/core/version.h").read_text("utf-8"))[1]
    results = [] if asked.no_suites else [Result(what, *suite(name)) for what, name in SUITES.items()]
    with bridge(), Device() as owly:
        owly.faults = []
        result, build = starts(owly, max(1, asked.starts))
        results.append(result)
        if not build.endswith(commit):
            sys.exit(
                f"the Owly has {build or 'an unknown build'}, not {commit}: install this commit first (make flash)"
            )
        owly.faults = []
        results += judged(use(owly, asked.hours * 3600), owly.faults, asked.hours * 3600)
    day = datetime.date.today().isoformat()
    path = asked.out / f"{day}-{commit}.md"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(page(version, build, day, computer(), results), encoding="utf-8")
    print(path.read_text(encoding="utf-8"))
    sys.exit(0 if all(result.passed for result in results) else 1)


if __name__ == "__main__":
    try:
        main()
    except OSError as problem:  # pyserial's errors are among these
        sys.exit(f"the Owly is gone from the USB cable, so nothing was written down: {problem}")
