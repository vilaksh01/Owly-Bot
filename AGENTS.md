# Working on Owly with a coding agent

This file is for coding agents such as Claude Code, Copilot, Cursor, opencode and Codex. They follow the same rules as
people do: [CONTRIBUTING.md](CONTRIBUTING.md) and [docs/ENGINEERING.md](docs/ENGINEERING.md). Find the page for the kind of
change you are making in the table below before you start. Most of the rules are checked by a program.

## Map

- `firmware/src` is the device. `core/` is logic with no hardware and is tested on a computer. `hal/` is hardware, `net/` and
  `services/` are links and background work, `ui/` and `apps/` are screens, and `script/` is Lua. What may use what:
  [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
- `bridge/owly_bridge/` is the computer side: `service/` is what keeps running, `agents/` the coding agents, `desk/` keys, music and
  games. `bridge/pack.py` packs it into the one `owly.py` that people download.
- `firmware/sim/` is the emulator: the same firmware on a computer, with stand-ins for the hardware.
- `firmware/test/` has the tests of `core/`, a file for each of its files (`sh firmware/test/run.sh gauge` runs one).
- `test/` has the Python tests (`python3 -m unittest discover -s test`), `test/emulator` compares pages in the emulator, `test/fuzz`
  gives the firmware messages meant to break it (`make fuzz`), and `test/device` presses a real device over USB (`make device`). `make record` does that and
  uses it for hours before a release, and writes the result to `docs/records`.
- `tools/` has `check.py` (the gate), `design.py`, `make_fonts.py`, `make_emoji.py`, `untranslated.py`, `coverage.py`, `simulate.py`, `record.py`, `lang_table.py`, and `device.py` and
  `emulator.py`, with which a program presses an Owly or the emulator. `tools/pictures/` makes the pictures of the documentation.
- `design/` holds the colours, grid and type, written from the code by `tools/design.py`. Do not edit it by hand.
- `docs/` has the documentation. The pictures in `docs/images` are captures from a device, made by `tools/pictures/screenshots.py`; those in `docs/images/renders` are 3D
  renders of the case with such captures on the screen.

## Check your work

    python3 tools/check.py            # everything a change has to pass (builds the firmware)
    python3 tools/check.py --quick    # without building the firmware
    make check, make quick            # the same, shorter to type

To try a Lua app on a connected Owly, over Bluetooth, with the bridge running:

    python3 bridge/owly.py watch my-app.lua --once    # prints the error and line if it has one

With a device on USB you can see and press the screen: `texts`, `touch X Y`, `drag X1 Y1 X2 Y2`, `page N`, `shot`,
`audit`. Send `audit` on every screen you change.

## Before you build

Review your own plan as the toughest expert would: find the cause and not the symptom, check what the library already does, name a
simpler way, and measure before and after on a device. Say what is not known. Disagree with a request when the facts do, and say
why. The questions, and what we got wrong before, are in [ENGINEERING](docs/ENGINEERING.md#question-it-first): add a line when we learn
something.

## Which page to read

| You are | Read |
|---|---|
| Starting, or reviewing | [CONTRIBUTING](CONTRIBUTING.md) (branches, pull requests, commits, credit), [ENGINEERING](docs/ENGINEERING.md), [GOVERNANCE](GOVERNANCE.md) |
| Moving code between layers, or adding a file | [ARCHITECTURE](docs/ARCHITECTURE.md), the [decisions](docs/DECISIONS.md) (read the one you would change) |
| Adding an app, a script, a theme or a driver | [EXTENDING](docs/EXTENDING.md), [learn](docs/learn/README.md) and `examples/` for the Lua style |
| Changing how something looks | [DESIGN](docs/DESIGN.md), [SCREENS](docs/SCREENS.md), [design/](design/README.md), decisions 6 and 7 |
| Changing the owl's moods | [OWL](docs/OWL.md), `core/owl/owl_mind.*`, `ui/owl_face.cpp` |
| Adding or changing a word on screen | [LANGUAGES](docs/LANGUAGES.md), decision 8. A word needs its nine translations in `core/lang.cpp`, then run `tools/make_fonts.py` |
| Changing a message, a bridge command or saved data | [PROTOCOL](docs/PROTOCOL.md), decision 5 |
| Touching agents, hooks, shortcuts or the bridge | [AUTOMATION](docs/AUTOMATION.md), [PROTOCOL](docs/PROTOCOL.md), decisions 3 and 4 |
| Touching hardware, pins or power | [HARDWARE](docs/HARDWARE.md), [PORTING](docs/PORTING.md), `hal/board.h` |
| Changing speed, memory or storage | [RELIABILITY](docs/RELIABILITY.md) |
| Testing, or saying something works | [TESTING](docs/TESTING.md), [TROUBLESHOOTING](docs/TROUBLESHOOTING.md) |
| Describing a feature to users | [FEATURES](docs/FEATURES.md) (works, try it, planned), [USER_GUIDE](docs/USER_GUIDE.md), [README](README.md) |
| Proposing something | [ROADMAP](docs/ROADMAP.md) |
| Writing about Owly for other people | [PITCH](docs/PITCH.md) |
| Releasing or crediting | [RELEASE](docs/RELEASE.md), [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES.md), [CHANGELOG](CHANGELOG.md) |
| Community pages | [COMMUNITY](docs/COMMUNITY.md), [CONTRIBUTORS](CONTRIBUTORS.md), [SUPPORT](SUPPORT.md) |
| Security or privacy | [SECURITY](SECURITY.md), and the privacy rules in [ENGINEERING](docs/ENGINEERING.md) |

[docs/README.md](docs/README.md) indexes all of it. When you add, rename or remove a page, update that index and this table.

## Standards

The checked ones fail `tools/check.py`. A reviewer looks for the rest.

| Standard | What it means here | Where |
|---|---|---|
| Layers | Each layer uses only those below it. Logic with no hardware goes in `core/`, and only `hal/` names a chip or the board's library | `check.py` layers and hardware, decision 1 |
| Tests | Test behaviour, not methods. A bug gets a test before the fix. Logic runs with sanitizers | `firmware/test/run.sh`, `test/` |
| Build | `-Werror`, cppcheck, and a size under 90% of the update slot | `check.py` |
| Style | `.clang-format` (Google style, 120 columns), `ruff format` and `ruff check` for Python 3.9 or newer with the standard library first, shellcheck, comments that say why | `.editorconfig`, `.clang-format` |
| Headers | Every first-party file starts with its SPDX licence and copyright line | `check.py` |
| Words | Short, in the terms phones use, through the one translation table, with no explanatory notes under switches | `check.py` fonts, decision 8 |
| Look | Colours from the theme, flat shapes, the grid `MARGIN`, `BOTTOM` and `KEY_H`, touch targets of at least 44 px, measured contrast | `audit`, `check.py` design files, decision 6 and 7 |
| Budgets | A page builds in under 80 ms, and about 95 KB of RAM is free at idle | the `ui: page N took M ms` line, `mem` |
| Interfaces | The protocol, the bridge's commands, files on the card and saved data only grow, at the end, and the changelog says so | [PROTOCOL](docs/PROTOCOL.md), decision 5 |
| Privacy | No accounts or servers of ours. The microphone is off until asked and keeps only a level. No keys or personal paths | `check.py` secrets, decision 4 |
| Credit | The creator's name stays in `NOTICE`, the headers and the credits. Contributors are credited the same way | `check.py` authorship, [CONTRIBUTING](CONTRIBUTING.md#credit) |
| Docs | Every Markdown link and picture resolves. Pictures are real captures with made-up content. Pages are plain and short | `check.py` doc links |

## Git

- Branch from `main` and name the branch for the change (`fix/`, `feature/`, `docs/`). Open a pull request. Only the
  creator commits to `main` directly, after `tools/check.py`. One idea per change, squash-merged.
- Commit messages say what changed and why, in the imperative. Do not add co-author trailers or "generated with" footers to
  commits or pull requests: the person who sends the change is its author.
- Commit only what is yours to share. No books or other people's files, personal paths, keys or build output.
- The version number changes only when a maintainer releases. New changes go in the changelog under the current version.

## Easy to miss

- Opening the serial port restarts the device, and installing freezes its screen for a minute. Ask, or say so, first.
- `demo` clears the user's own content from the screen. Pictures and demos use made-up content, and a real session is checked
  for names, accounts and paths before a picture of it is published.
- Do not inject a "now playing" into a device in normal use. It counts toward the music history. Use `music` (a test song the
  history ignores).
- Never press media, lock or shortcut keys on a computer or phone that is connected, and keep sounds low. Test commands change
  memory only.
- Do not change the user's Claude settings, hooks or startup items without asking. `owly.py install claude` and
  `owly.py autostart` do, and both keep a backup.
- Colours come from the theme (`pal`, `SIGNAL`). Keys keep to the grid in `ui/ui_kit.h`.
- Words on screen are short and use the terms phones use.
- Comments say why, briefly. Add no layer or file without a second use or a test.
