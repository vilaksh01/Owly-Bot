#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""How much of the code the tests run, by line and by the ways through it.

    python3 tools/coverage.py             both sides, and whether they are still above their floor
    python3 tools/coverage.py --missing   also the lines no test runs

The firmware's logic (src/core) is measured with clang's own coverage, the bridge with coverage.py. The floors only go
up: raise one when the tests have. A high figure does not make a test good; a line at zero is one nobody has checked.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FLOORS = {"firmware": (98, 92), "bridge": (63, 54)}  # percent of the lines, and of the branches


def llvm(tool):
    """The command for a tool of this computer's clang: Xcode hides it, and Debian puts its version in the name."""
    if shutil.which("xcrun"):
        return ["xcrun", tool]
    path = subprocess.check_output(["clang", f"-print-prog-name={tool}"], text=True).strip()
    if not shutil.which(path):
        sys.exit(f"{tool} is missing: install llvm")
    return [path]


def firmware(folder, missing):
    """[(file, line %, branch %)], and the totals, of the logic tests."""
    env = {
        **os.environ,
        "CXX": "clang++",
        "OUT": str(folder),
        "CHECKS": "-O0 -fprofile-instr-generate -fcoverage-mapping",
        "LLVM_PROFILE_FILE": str(folder / "raw"),
    }
    done = subprocess.run(
        ["sh", str(ROOT / "firmware/test/run.sh")], env=env, capture_output=True, text=True, check=False
    )
    if done.returncode:
        sys.exit(done.stdout + done.stderr)
    subprocess.run([*llvm("llvm-profdata"), "merge", folder / "raw", "-o", folder / "data"], check=True)
    seen = [folder / "tests", f"-instr-profile={folder / 'data'}", "-ignore-filename-regex=/test/"]
    said = subprocess.run([*llvm("llvm-cov"), "export", "-summary-only", *seen], capture_output=True, check=True)
    data = json.loads(said.stdout)["data"][0]
    if missing:
        shown = subprocess.run([*llvm("llvm-cov"), "show", *seen], capture_output=True, text=True, check=True).stdout
        for line in shown.splitlines():
            parts = line.split("|", 2)
            if line.startswith("/") or (len(parts) == 3 and parts[1].strip() == "0"):
                print(line)

    def percent(about):
        return about["lines"]["percent"], about["branches"]["percent"]

    source = ROOT / "firmware/src"
    files = [(Path(f["filename"]).relative_to(source).as_posix(), *percent(f["summary"])) for f in data["files"]]
    return files, percent(data["totals"])


def bridge(folder, missing):
    """The same of the bridge's tests."""
    tool, data = [sys.executable, "-m", "coverage"], f"--data-file={folder / 'python'}"
    tests = ["-m", "unittest", "discover", "-b", "-s", "test"]
    done = subprocess.run(
        [*tool, "run", "--branch", data, "--source=bridge/owly_bridge", *tests],
        cwd=ROOT,
        capture_output=True,
        text=True,
        stdin=subprocess.DEVNULL,
        check=False,
    )
    if done.returncode:
        sys.exit(done.stdout + done.stderr)
    subprocess.run([*tool, "json", "-q", data, "-o", folder / "python.json"], cwd=ROOT, check=True)
    report = json.loads((folder / "python.json").read_text(encoding="utf-8"))

    def percent(about):
        lines, branches = about["num_statements"], about["num_branches"]
        return (
            100 * about["covered_lines"] / lines if lines else 100,
            100 * about["covered_branches"] / branches if branches else 100,
        )

    if missing:
        for name, about in report["files"].items():
            print(name, "never run:", *about["missing_lines"])
    return [(name, *percent(about["summary"])) for name, about in report["files"].items()], percent(report["totals"])


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("--missing", action="store_true", help="also the lines no test runs")
    missing, low = args.parse_args().missing, []
    for name, measure in (("firmware", firmware), ("bridge", bridge)):
        with tempfile.TemporaryDirectory() as folder:
            files, total = measure(Path(folder), missing)
        for file, lines, branches in sorted(files, key=lambda row: row[2]):
            print(f"{lines:6.1f}% {branches:6.1f}%  {file}")
        print(f"{total[0]:6.1f}% {total[1]:6.1f}%  {name}: lines, branches (at least {FLOORS[name]})\n")
        if any(reached < floor for reached, floor in zip(total, FLOORS[name])):
            low.append(name)
    sys.exit("below its floor: " + ", ".join(low) if low else 0)


if __name__ == "__main__":
    main()
