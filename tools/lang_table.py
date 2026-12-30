# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Reads the table of words in firmware/src/core/lang.cpp, for the tools that check it or draw its letters."""

import re
from pathlib import Path

LANG_CPP = Path(__file__).resolve().parent.parent / "firmware/src/core/lang.cpp"
LANGS = ("es", "fr", "de", "pt", "fil", "id", "zh", "ja", "ko")  # the columns after English
ROW = re.compile(r'^\s*\{"((?:[^"\\]|\\.)*)", \{(.*)\}\},\s*$', re.MULTILINE)
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')
NAMES = re.compile(r"names\[LANGS\] = \{(.*?)\};", re.DOTALL)
PUNCTUATION = "，。、！？：；（）「」『』・～"
FIRST_DRAWN = 0x2E80  # the Latin fonts have every letter below


def table(text=None):
    """{word: {language: translation}}."""
    words = {}
    for word, row in ROW.findall(LANG_CPP.read_text(encoding="utf-8") if text is None else text):
        strings = STRING.findall(row)
        if len(strings) != len(LANGS):
            raise ValueError(f"lang.cpp: {word!r} has {len(strings)} translations, not {len(LANGS)}")
        words[word] = dict(zip(LANGS, strings))
    return words


def letters(lang):
    """The letters a font for this language needs a picture of. The Language list shows every language in its own
    letters, whatever is chosen, so their names are in all of them."""
    text = LANG_CPP.read_text(encoding="utf-8")
    shown = "".join([PUNCTUATION, *(row[lang] for row in table(text).values()), *STRING.findall(NAMES.search(text)[1])])
    return {letter for letter in shown if ord(letter) >= FIRST_DRAWN}
