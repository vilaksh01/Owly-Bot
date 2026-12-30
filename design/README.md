<h1 align="center"><img src="../docs/images/brand/pages/design-readme.svg" alt="Design files" width="100%"></h1>

The blueprint for anyone who draws, themes, prints a case or builds a new screen for Owly.

| File | What it is |
|---|---|
| `tokens.json` | Colours of every theme, the grid, the type sizes, the six rules and the icon names |
| `themes.svg` | Every theme as swatches: accent, background, card, raised, text, dim |
| `grid.svg` | The 320 x 240 screen with its margin, bottom line and main key |
| `../docs/images/brand/` | The README's animated art, written by `tools/pictures/brand.py` |
| `../docs/images/demo.gif` | A real agent flow, recorded from a real Owly |
| `../firmware/assets/walls/` | The wallpapers (NASA photographs) |
| `../firmware/src/ui/fonts/` | Latin and CJK fonts, with their licences |

These three are **written by a program from the firmware's own source**, so they cannot drift from it:

    python3 tools/design.py            # rewrite
    python3 tools/design.py --check    # fail if out of date (part of tools/check.py)

Change a colour in `firmware/src/core/look/theme.cpp`, run the program, commit both. The rules for changing the
look are in [DESIGN.md](../docs/DESIGN.md).

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
