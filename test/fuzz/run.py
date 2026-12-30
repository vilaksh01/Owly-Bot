#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Messages no computer would send, given to the firmware to see whether anything breaks.

    python3 test/fuzz/run.py [SECONDS]      0: only the inputs that broke it before

Runs the emulator's build of the firmware with memory and arithmetic checks (firmware/sim/fuzz). It starts from the
messages in docs/PROTOCOL.md. An input that breaks it is saved in test/fuzz/found: fix the cause, and keep the file, for
it is tried again on every run. Needs what firmware/sim/build.py needs, and a clang with libFuzzer (brew install llvm).
"""

import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "firmware/sim"))
import build

FOUND = Path(__file__).parent / "found"
AT_ONCE = max(1, (os.cpu_count() or 2) // 2)  # leaves the computer usable
MORE = ('{"time":[1798189200,19800]}', '{"total":3,"running":1,"waiting":1,"msg":"approve: Bash","prompt":{"id":"r1"}}')


def documented():
    """The example messages of the protocol."""
    text = (ROOT / "docs/PROTOCOL.md").read_text(encoding="utf-8")
    return [line for line in re.findall(r"`(\{.*?\})`", text) if line.startswith(('{"cmd"', '{"time"', '{"total"'))]


def words(messages):
    """Every key and text in them, in quotes, for the fuzzer to put together."""
    found = set(re.findall(r'"[^"\\]+"', "".join(messages))) | {
        '"cmd":',
        "true",
        "null",
        "-1",
        "1e39",
        "4294967295",
        "[]",
    }
    return "".join(json.dumps(word, ensure_ascii=True) + "\n" for word in sorted(found))


def fuzz(program, seconds):
    messages = documented() + list(MORE)
    with tempfile.TemporaryDirectory(prefix="owly-fuzz-") as made:
        folder = Path(made)
        (folder / "words").write_text(words(messages), encoding="ascii")
        seeds, kept = folder / "seeds", folder / "kept"
        seeds.mkdir()
        kept.mkdir()
        for i, message in enumerate(messages):
            (seeds / f"{i}").write_text(f"{i % 22}\n{message}\n{message}\n", encoding="utf-8")
        checks = {"UBSAN_OPTIONS": "print_stacktrace=1", "ASAN_OPTIONS": "detect_leaks=0"}
        known = sorted(str(path) for path in FOUND.iterdir())
        runs = [[str(program), *known]] if known else []
        options = [f"-dict={folder / 'words'}", f"-artifact_prefix={FOUND}/", "-max_len=6000", "-timeout=20"]
        if seconds:
            each = [f"-max_total_time={seconds}", "-print_final_stats=1", "-reload=1", str(kept), str(seeds)]
            runs += [[str(program), *options, *each]] * AT_ONCE
        started = []
        for i, command in enumerate(runs):
            card, log = folder / f"card{i}", (folder / f"log{i}").open("w+", errors="replace")
            env = {**os.environ, **checks, "OWLY_SIM_CARD": str(card)}
            started.append((subprocess.Popen(command, stdout=log, stderr=log, env=env), log))
        broke = 0
        for process, log in started:
            process.wait()
            log.seek(0)
            said = log.read()
            if process.returncode:
                broke += 1
                print(report(said))
            elif "executed_units" in said:
                print(
                    re.findall(r"executed_units: *(\d+)", said)[-1],
                    "inputs, ways through reached:",
                    re.findall(r"cov: (\d+)", said)[-1],
                )
        return broke


def report(said):
    """What went wrong and where in our own code, out of all it printed."""
    lines = said.splitlines()
    at = next(
        (i for i, line in enumerate(lines) if "runtime error" in line or "ERROR: " in line), max(0, len(lines) - 30)
    )
    ours = [line for line in lines[at:] if "#" not in line or "/firmware/" in line]
    return "\n".join(ours[:25])


if __name__ == "__main__":
    made = build.build(build.SIM / "build-fuzz", fuzz=True)
    sys.exit(1 if fuzz(made, int(sys.argv[1]) if len(sys.argv) > 1 else 60) else 0)
