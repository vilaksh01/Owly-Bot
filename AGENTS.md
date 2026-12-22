# Working on Owly with a coding agent

This file is for coding agents such as Claude Code, Copilot, Cursor, opencode and Codex. They
follow the same rules as people do, described in [CONTRIBUTING.md](CONTRIBUTING.md) and the
[engineering handbook](docs/ENGINEERING.md). Read the page for the kind of change you are making
(below) before you start: the rules are written down, and most of them are checked by a program.

## Map

- `firmware/src`: the device. Layers and what may use what: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
  `core/` is logic with no hardware and is tested on a computer; `hal/` is hardware; `net/` and
  `services/` are links and background work; `ui/` and `apps/` are screens; `script/` is Lua.
- `bridge/owly.py`: the computer side. One file on purpose; the device hands it out.
- `test/`: bridge tests, and `*_e2e.py` which press a real device over USB.
- `tools/`: `check.py` (the gate), `design.py`, `make_fonts.py`, `make_emoji.py`, `untranslated.py`, `simulate.py`.
- `design/`: the colours, grid and type, written from the code by `tools/design.py`. Do not edit by hand.
- `docs/`: everything below. `docs/images` are real captures from a device, made by `firmware/tools/screenshots.py`.

## Check your work

    python3 tools/check.py            # everything a change has to pass (builds the firmware)
    python3 tools/check.py --quick    # without building the firmware
    make check, make quick            # the same, shorter to type

To try a Lua app on a connected Owly, over Bluetooth, with the bridge running:

    python3 bridge/owly.py watch my-app.lua --once    # prints the error and line if it has one

With a device on USB you can see and press the screen: `texts`, `touch X Y`,
`drag X1 Y1 X2 Y2`, `page N`, `shot`, `audit`. Send `audit` on every screen you change.

## What to read for the change you are making

| You are | Read |
|---|---|
| Starting, or reviewing | [CONTRIBUTING](CONTRIBUTING.md) (branches, pull requests, commits), [ENGINEERING](docs/ENGINEERING.md) (the rules and what a review asks), [GOVERNANCE](GOVERNANCE.md) |
| Moving code between layers, adding a file | [ARCHITECTURE](docs/ARCHITECTURE.md), [decisions](docs/adr/README.md) (read the one you would change) |
| Adding an app, a script or a driver | [EXTENDING](docs/EXTENDING.md), [learn](docs/learn/README.md) and `examples/` for the Lua style |
| Changing how something looks | [DESIGN](docs/DESIGN.md), [design/](design/README.md), decisions 6 and 7 |
| Adding or changing a word on screen | [LANGUAGES](docs/LANGUAGES.md), decision 8; every word needs its nine translations in `core/lang.cpp`, then `tools/make_fonts.py` |
| Changing a message, a bridge command, saved data | [PROTOCOL](docs/PROTOCOL.md), decision 5 |
| Touching agents, hooks, shortcuts or the bridge | [AUTOMATION](docs/AUTOMATION.md), [PROTOCOL](docs/PROTOCOL.md), decisions 3 and 4 |
| Changing speed, memory, storage or anything that must stay up | [RELIABILITY](docs/RELIABILITY.md) |
| Testing, or claiming something works | [TESTING](docs/TESTING.md), [TROUBLESHOOTING](docs/TROUBLESHOOTING.md) |
| Describing a feature to users | [FEATURES](docs/FEATURES.md) (works, try it, planned), [USER_GUIDE](docs/USER_GUIDE.md), [README](README.md) |
| Planning or proposing | [ROADMAP](docs/ROADMAP.md), [IDEAS](docs/IDEAS.md), [GOOD_FIRST_ISSUES](docs/GOOD_FIRST_ISSUES.md) |
| Another board | [PORTING](docs/PORTING.md), [SIMULATOR](docs/SIMULATOR.md) |
| Publishing, packaging, crediting | [RELEASE](docs/RELEASE.md), [DISTRIBUTION](docs/DISTRIBUTION.md), [ATTRIBUTION](docs/ATTRIBUTION.md), [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES.md) |
| Community pages | [COMMUNITY](docs/COMMUNITY.md), [SHOWCASE](docs/SHOWCASE.md), [STORIES](docs/STORIES.md), [CONTRIBUTORS](CONTRIBUTORS.md), [SUPPORT](SUPPORT.md) |
| Security or privacy | [SECURITY](SECURITY.md), the privacy rules in [ENGINEERING](docs/ENGINEERING.md) |

[docs/README.md](docs/README.md) is the index of all of it.

## Standards in force

The ones that are checked fail `tools/check.py`; the others are what a review looks for.

| Standard | What it means here | Where |
|---|---|---|
| Layers | Each layer uses only those below it; logic with no hardware lives in `core/` | `check.py` layers, ADR 1 |
| Tests | Behaviour, not methods; a bug gets a test before the fix; logic runs with sanitizers | `firmware/test/run.sh`, `test/`, [ENGINEERING](docs/ENGINEERING.md) |
| Build | `-Werror`, cppcheck, size under 90% of the update slot | `check.py` |
| Style | `.clang-format` (Google style, 120 columns), Python 3.9 or newer with the standard library first, comments say why | `.editorconfig`, `.clang-format` |
| Headers | Every first-party file starts with its SPDX licence and copyright line | `check.py` |
| Words | Short, in the terms phones use, through the one translation table; no explanatory notes under switches | `check.py` fonts, ADR 8 |
| Look | Colours from the theme, flat shapes, the grid `MARGIN`, `BOTTOM`, `KEY_H`, touch targets of 44 px, contrast measured | `audit`, `check.py` design files, ADR 6 and 7 |
| Budgets | A page builds in under 80 ms, about 95 KB of RAM free at idle | the `ui: page N took M ms` line, `mem` |
| Interfaces | The protocol, the bridge's commands, files on the card and saved data only grow, at the end; the changelog says so | [PROTOCOL](docs/PROTOCOL.md), ADR 5 |
| Privacy | No accounts or servers of ours; the microphone is off until asked and keeps only a level; no keys or personal paths | `check.py` secrets, ADR 4 |
| Credit | The creator line stays in `NOTICE`, the headers and the credits; contributors are credited the same way | `check.py` authorship, [ATTRIBUTION](docs/ATTRIBUTION.md) |
| Links and pictures | Every Markdown link and picture resolves; pictures are real captures with made-up content | `check.py` doc links |

## Git

- Branch from `main` and name it for the change (`fix/`, `feature/`, `docs/`). Open a pull request; `main` is
  not pushed to directly. One idea per change, squash-merged.
- Commit messages: what changed and why, in the imperative. Do not add co-author trailers or
  "generated with" footers to commits or pull requests: the person who sends the change is its author.
- Commit only what is yours to share: no books or other people's files, personal paths, keys or build output.
- The version number changes only when a maintainer releases. New changes go in the changelog under the current version.

## Rules that are easy to miss

- Opening the serial port restarts the device, and installing freezes its screen for a minute.
  Ask or say so first.
- `demo` clears the user's own content from the screen before any screenshot. Pictures and demos
  use made-up content only: no real messages, names, places, files or account details.
- Never press media, lock or shortcut keys on a computer or phone that is connected, and keep sounds low.
  Test commands change memory only.
- Do not change the user's Claude settings, hooks or startup items without asking. `owly.py install claude`
  and `owly.py autostart` do, and keep a backup.
- Colours come from the theme (`pal`, `SIGNAL`). Keys keep to the grid in `ui/ui_kit.h`
  (`MARGIN`, `BOTTOM`, `KEY_H`).
- Words on screen are short and use the terms phones use.
- Comments say why, briefly. No new layer or file without a second use or a test.
