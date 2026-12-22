# Design files

The blueprint for anyone who draws, themes, prints a case or builds a new screen for Owly.

| File | What it is |
|---|---|
| `tokens.json` | Colours of every theme, the grid, the type sizes, the six rules and the icon names |
| `themes.svg` | Every theme as swatches: accent, background, card, raised, text, dim |
| `grid.svg` | The 320 x 240 screen with its margin, bottom line and main key |
| `../docs/images/banner.svg` | The drawn logo |
| `../docs/images/demo.gif` | A real agent flow, recorded from a real Owly |
| `../firmware/assets/walls/` | The wallpapers (NASA photographs) |
| `../firmware/src/ui/fonts/` | Latin and CJK fonts, with their licences |

These three are **written by a program from the firmware's own source**, so they cannot drift from it:

    python3 tools/design.py            # rewrite
    python3 tools/design.py --check    # fail if out of date (part of tools/check.py)

Change a colour in `firmware/src/ui/ui_kit.cpp`, run the program, commit both. The rules for changing the
look are in [DESIGN.md](../docs/DESIGN.md).
