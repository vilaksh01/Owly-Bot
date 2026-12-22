#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Lists the words in the screens' code that firmware/src/core/lang.cpp has no translation for.

    python3 tools/untranslated.py            # every screen
    python3 tools/untranslated.py settings   # files whose name has this in it

A word is a string that starts with a capital letter or holds a space and is made of letters. It is
a guide for people adding a language, not a test: some of what it lists is not shown to anyone.
"""
import glob, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "firmware/src")


def strings(code):
    code = re.sub(r"//[^\n]*", "", code)
    code = re.sub(r"/\*.*?\*/", "", code, flags=re.S)
    code = re.sub(r"'(?:\\.|[^'\\])'", "''", code)
    return re.findall(r'"((?:\\.|[^"\\\n])*)"', code)


def translated():
    text = open(os.path.join(SRC, "core/lang.cpp"), encoding="utf-8").read()
    return set(re.findall(r'^\s*\{"((?:[^"\\]|\\.)*)", \{', text, re.M))


def main():
    pick = sys.argv[1] if len(sys.argv) > 1 else ""
    known = translated()
    total = 0
    for path in sorted(glob.glob(SRC + "/apps/*.cpp") + glob.glob(SRC + "/ui/*.cpp")):
        if pick not in os.path.basename(path):
            continue
        missing = []
        for s in strings(open(path, encoding="utf-8").read()):
            if s in known or s in missing:
                continue
            if not re.fullmatch(r"[A-Z][A-Za-z' ,.\-?!]*[a-z?!.]|[A-Z][a-z]+", s) or len(s) < 3:
                continue
            missing.append(s)
        if missing:
            total += len(missing)
            print(f"{os.path.relpath(path, ROOT)} ({len(missing)})")
            print("   " + " | ".join(missing))
    print(f"{total} words without a translation")


if __name__ == "__main__":
    main()
