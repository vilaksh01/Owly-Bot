<h1 align="center"><img src="../docs/images/brand/pages/docs-languages.svg" alt="Languages" width="100%"></h1>

Owly's screens come in English, Spanish, French, German, Portuguese, Filipino, Indonesian,
Chinese (simplified), Japanese and Korean. Pick one in **Settings, Language**. It applies at once,
to every screen, the date, and the words that belong to the apps.

## How it works

- Every word on a screen is looked up in one table, `firmware/src/core/lang.cpp`. English is what
  the code says; a row gives the same words in the other languages. A word with no row shows in
  English, so a missing translation is never a blank.
- Dates are written the way each language writes them ("martes, 22 de diciembre",
  "12月22日 火曜日"). That code is `dateText()` in the same file.
- Words put together from parts, such as "Volume Mid, Vibration High", are built from words in the
  table with `T("Volume")`, so they follow the language too.
- Chinese, Japanese and Korean need their own letters. `tools/make_fonts.py` reads the table and
  makes a small font for each language from [Noto Sans CJK](https://github.com/notofonts/noto-cjk)
  (SIL OFL): a few hundred letters, not twenty thousand. It also makes the 2,350 everyday Korean
  syllables, for what arrives from a phone. The generated files are in `firmware/src/ui/fonts`.

## Add or fix a translation

You do not need a device.

1. Open `firmware/src/core/lang.cpp`. Each row is `{"English", {es, fr, de, pt, fil, id, zh, ja, ko}}`.
2. Change a word, or add a row at the top. Keep it as short as the English: the screens were laid
   out for it. The tests refuse a translation that is more than twice as long, and Latin-script
   languages may use only the letters in Latin-1 (so no curly quotes, and "..." for the dots).
3. If you touched Chinese, Japanese or Korean, run `python3 tools/make_fonts.py --fonts DIR`
   (`DIR` holds the three Noto Sans CJK files named at the top of the script).
   `python3 tools/check.py` tells you when you forgot.
4. `sh firmware/test/run.sh` checks the table. To see what still has no translation:
   `python3 tools/untranslated.py` (or `... settings`).

Use the words a phone of that language uses for the same thing. Ask a native speaker to look at
what you wrote if you can.

## Add a language

Add a column to every row, a name to `names[]` and a value to `enum Lang` in `core/lang.h`, and the
weekday and month names in `lang.cpp`. For a Latin script that is all. For another script, add
its letters to `tools/make_fonts.py` and `ui/fonts.cpp`.

## What does not work yet

- **Hindi, Tamil, Bengali and other Indian scripts, Thai, Arabic shaping.** LVGL draws one letter
  after another and does not join them the way these scripts need, so the vowel signs land in the
  wrong place. A full shaping library (HarfBuzz) is too big for this chip. The way through is to
  shape Owly's own fixed words ahead of time, on a computer, into a bitmap font, so they look
  right; text that arrives from a phone would still look wrong, so it would be shown as a
  placeholder. This is not built. See the [roadmap](ROADMAP.md).
- **Typing in Chinese, Japanese or Korean.** The on-screen keys are Latin letters and emoji. There is
  no input method.
- **The Night owl screensaver** writes its date with a built-in font that has no Chinese, Japanese
  or Korean letters, so the date is in English there.
- Right-to-left layout is on in LVGL, and Arabic, Hebrew and Persian letters are in the fonts, but
  there are no Arabic or Hebrew translations yet.

## Emoji

Owly draws emoji as small pictures: 77 of the most used, cut from
[Noto Emoji](https://github.com/googlefonts/noto-emoji) (Apache-2.0) at 20 pixels, in
`firmware/assets/emoji.bin`. `tools/make_emoji.py` builds that file. Every font ends its chain with
them, so a message with an emoji shows it, and the keypad has an emoji page.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
