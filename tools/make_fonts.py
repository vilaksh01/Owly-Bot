#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Builds the Chinese, Japanese and Korean fonts from the words Owly shows.

Every word in firmware/src/core/lang.cpp gets its letters into a small font, so a screen in
Japanese needs a few hundred pictures of letters, not twenty thousand. Run it again after
adding or changing a word in those languages:

    python3 tools/make_fonts.py --fonts DIR --converter PATH

DIR holds NotoSansSC-Regular.otf, NotoSansJP-Regular.otf and NotoSansKR-Regular.otf (SIL OFL,
https://github.com/notofonts/noto-cjk, Sans/SubsetOTF/SC, JP and KR). PATH is the lv_font_conv
program (npm install lv_font_conv); leave it out to use `npx`.

Writes firmware/src/ui/fonts/owly_{zh,ja,ko}_{12,14,16,20}.c, owly_ko_common_16.c (the 2,350
everyday Korean syllables, for what arrives from a phone) and cjk_chars.txt, which
tools/check.py compares with lang.cpp so a word with a missing letter is caught.
"""

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG_CPP = os.path.join(ROOT, "firmware/src/core/lang.cpp")
OUT = os.path.join(ROOT, "firmware/src/ui/fonts")
SIZES = [12, 14, 16, 20]
FONTS = {"zh": "NotoSansSC-Regular.otf", "ja": "NotoSansJP-Regular.otf", "ko": "NotoSansKR-Regular.otf"}
COLUMN = {"zh": 6, "ja": 7, "ko": 8}  # after English in each row of lang.cpp: es fr de pt fil id zh ja ko
NAMES = re.compile(r"names\[LANGS\] = \{(.*?)\};", re.S)
PUNCTUATION = "，。、！？：；（）「」『』・～"


def table():
    """The translations of lang.cpp, one list of nine strings per row, and the language names."""
    text = Path(LANG_CPP).read_text(encoding="utf-8")
    rows = []
    for line in text.splitlines():
        m = re.match(r'\s*\{"((?:[^"\\]|\\.)*)", \{(.*)\}\},\s*$', line)
        if m:
            strings = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(2))
            if len(strings) != 9:
                sys.exit(f"lang.cpp: {m.group(1)!r} has {len(strings)} translations, not 9")
            rows.append(strings)
    names = re.findall(r'"([^"]*)"', NAMES.search(text).group(1))
    return rows, names


def letters(rows, names, lang):
    chars = set(PUNCTUATION)
    for row in rows:
        chars.update(row[COLUMN[lang]])
    for name in names:  # the Language list shows every language in its own letters, whatever is chosen
        chars.update(name)
    return sorted(c for c in chars if ord(c) >= 0x2E80)  # the Latin fonts have the rest


def kana():
    return [chr(c) for c in list(range(0x3041, 0x3097)) + list(range(0x30A1, 0x30FB)) + [0x30FC]]


def korean_everyday():
    out = []
    for lead in range(0xB0, 0xC9):  # KS X 1001: the syllables in common use
        for trail in range(0xA1, 0xFF):
            try:
                out.append(bytes([lead, trail]).decode("euc_kr"))
            except UnicodeDecodeError:
                pass
    return out


def convert(converter, font, chars, size, bpp, name):
    command = converter + [
        "--font",
        font,
        "--symbols",
        "".join(chars),
        "--size",
        str(size),
        "--bpp",
        str(bpp),
        "--no-kerning",
        "--no-compress",
        "--format",
        "lvgl",
        "--lv-include",
        "lvgl.h",
        "--lv-font-name",
        name,
        "-o",
        os.path.join(OUT, name + ".c"),
    ]
    subprocess.run(command, check=True)
    # The converter writes its command line into the file: keep this computer's folders out of it.
    path = os.path.join(OUT, name + ".c")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    for full in (font, path):
        text = text.replace(" " + full, " " + os.path.basename(full))
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--fonts", required=True, help="the folder with the three Noto Sans CJK files")
    ap.add_argument("--converter", help="path to lv_font_conv; npx if left out")
    args = ap.parse_args()
    converter = [args.converter] if args.converter else ["npx", "--yes", "lv_font_conv"]
    rows, names = table()
    record = []
    for lang, file in FONTS.items():
        path = os.path.join(args.fonts, file)
        if not os.path.exists(path):
            sys.exit(f"missing {path}")
        chars = letters(rows, names, lang)
        if lang == "ja":
            chars = sorted(set(chars) | set(kana()))
        record.append(f"{lang} {''.join(chars)}")
        for size in SIZES:
            convert(converter, path, chars, size, 4, f"owly_{lang}_{size}")
        print(f"{lang}: {len(chars)} letters")
    convert(converter, os.path.join(args.fonts, FONTS["ko"]), korean_everyday(), 16, 2, "owly_ko_common_16")
    Path(OUT, "cjk_chars.txt").write_text("\n".join(record) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
