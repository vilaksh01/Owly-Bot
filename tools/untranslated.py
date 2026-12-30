#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Lists the words in the screens' code that firmware/src/core/lang.cpp has no translation for.

    python3 tools/untranslated.py            # every screen
    python3 tools/untranslated.py settings   # files whose name has this in it

A word is a string that starts with a capital letter or holds a space and is made of letters. It is
a guide for people adding a language, not a test: some of what it lists is not shown to anyone.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware/src"
WORD = re.compile(r"[A-Z][A-Za-z' ,.\-?!]*[a-z?!.]|[A-Z][a-z]+")


def strings(code):
    code = re.sub(r"//[^\n]*", "", code)
    code = re.sub(r"/\*.*?\*/", "", code, flags=re.S)
    code = re.sub(r"'(?:\\.|[^'\\])'", "''", code)
    return re.findall(r'"((?:\\.|[^"\\\n])*)"', code)


def translated():
    text = (SRC / "core/lang.cpp").read_text(encoding="utf-8")
    return set(re.findall(r'^\s*\{"((?:[^"\\]|\\.)*)", \{', text, re.M))


def main():
    pick = sys.argv[1] if len(sys.argv) > 1 else ""
    known, total = translated(), 0
    for path in sorted(SRC.glob("apps/*.cpp")) + sorted(SRC.glob("ui/*.cpp")):
        if pick not in path.name:
            continue
        words = dict.fromkeys(strings(path.read_text(encoding="utf-8")))  # each once, in order
        missing = [word for word in words if word not in known and len(word) > 2 and WORD.fullmatch(word)]
        if missing:
            total += len(missing)
            print(f"{path.relative_to(ROOT)} ({len(missing)})\n   " + " | ".join(missing))
    print(f"{total} words without a translation")


if __name__ == "__main__":
    main()
