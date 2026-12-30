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
import subprocess
import sys
from pathlib import Path

from lang_table import letters

OUT = Path(__file__).resolve().parent.parent / "firmware/src/ui/fonts"
SIZES = (12, 14, 16, 20)
FONTS = {"zh": "NotoSansSC-Regular.otf", "ja": "NotoSansJP-Regular.otf", "ko": "NotoSansKR-Regular.otf"}
KANA = {chr(code) for code in [*range(0x3041, 0x3097), *range(0x30A1, 0x30FB), 0x30FC]}


def korean_everyday():
    """The syllables in common use: rows 0xB0 to 0xC8 of KS X 1001."""
    rows = (bytes([lead, trail]) for lead in range(0xB0, 0xC9) for trail in range(0xA1, 0xFF))
    return "".join(pair.decode("euc_kr", "ignore") for pair in rows)


def convert(converter, font, drawn, size, bpp, name):
    out = OUT / f"{name}.c"
    options = (
        f"--size {size} --bpp {bpp} --no-kerning --no-compress --format lvgl --lv-include lvgl.h --lv-font-name {name}"
    )
    subprocess.run([*converter, "--font", font, "--symbols", drawn, *options.split(), "-o", out], check=True)
    # The converter writes its command line into the file: keep this computer's folders out of it.
    text = out.read_text(encoding="utf-8")
    for path in (font, out):
        text = text.replace(f" {path}", f" {path.name}")
    out.write_text(text, encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--fonts", required=True, type=Path, help="the folder with the three Noto Sans CJK files")
    ap.add_argument("--converter", help="path to lv_font_conv; npx if left out")
    args = ap.parse_args()
    converter = [args.converter] if args.converter else ["npx", "--yes", "lv_font_conv"]
    missing = [name for name in FONTS.values() if not (args.fonts / name).exists()]
    if missing:
        sys.exit(f"not in {args.fonts}: {', '.join(missing)}")
    record = []
    for lang, file in FONTS.items():
        drawn = "".join(sorted(letters(lang) | (KANA if lang == "ja" else set())))
        record.append(f"{lang} {drawn}\n")
        for size in SIZES:
            convert(converter, args.fonts / file, drawn, size, 4, f"owly_{lang}_{size}")
        print(f"{lang}: {len(drawn)} letters")
    convert(converter, args.fonts / FONTS["ko"], korean_everyday(), 16, 2, "owly_ko_common_16")
    (OUT / "cjk_chars.txt").write_text("".join(record), encoding="utf-8")


if __name__ == "__main__":
    main()
