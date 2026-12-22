# Helping with Owly

Owly is made by people who like small, well-made things. You are welcome here, whether this is
your first pull request or your five hundredth. You do not need the hardware for most of it.

Hack on it. Change things, break them, make something odd. This is a project for building, and your ideas,
apps and fixes are the reason it grows. You are credited for what you make ([how](docs/ATTRIBUTION.md)).

## Your first contribution

Pick something from [docs/GOOD_FIRST_ISSUES.md](docs/GOOD_FIRST_ISSUES.md): fix a translation,
write a ten-line Lua program, add a screensaver. Open an issue to say you are on it, or just open a
pull request if it is small. If you get stuck, say where, and someone will help. Nobody will
think the worse of you for asking.

## Build and test

    git clone https://github.com/vilaksh01/Owly-Bot && cd Owly-Bot
    pip install -r tools/requirements.txt   # once, for the simulator
    python3 tools/check.py --quick          # a few seconds: logic tests, examples, layers, fonts
    python3 tools/check.py                  # everything a change has to pass (builds the firmware)

`check.py` builds the firmware with warnings treated as errors, runs static analysis, keeps the
firmware within its size limit, checks which layers include which, runs the tests and the example
programs, checks that the language fonts have every letter, and looks for keys that should not be
committed. GitHub runs the same command on every pull request.

- Without a device: `sh firmware/test/run.sh` runs the logic on your computer, and
  `python3 tools/simulate.py examples/ball.lua` runs a Lua program.
- With one: `cd firmware && pio run -t upload`. Installing freezes the screen for about a minute.
- `python firmware/tools/screenshots.py` retakes the pictures in `docs/images` with made-up content.
- The tests ending in `_e2e.py` press buttons on a real device over USB. Stop the bridge first and do
  not touch the screen while they run.

## How a change gets in

`main` is always something that could be released, and nobody pushes to it directly, maintainers
included. Every change arrives as a pull request:

1. Fork the repository (a maintainer branches in it) and start from the latest `main`.
2. Name the branch for the change: `fix/bridge-windows-path`, `feature/weather-hours`,
   `docs/install-android`.
3. Commit in small steps. The first line says what changed, in about 70 characters
   ("Fix the shuffle key on Android"); the lines after it say why.
4. Run `python3 tools/check.py`, then open a pull request against `main`. The template asks what you
   tried it on.
5. CI runs the same checks on macOS, Windows and Linux. A red check comes first: if it is not clear
   why, ask in the pull request.
6. A maintainer reviews. Answer comments by pushing more commits to the same branch.
7. When it is approved and green, it is squash-merged so `main` keeps one commit per change, and the
   branch is deleted. A change that is several steps worth keeping is merged as they are.

A change that users will notice also adds a line to [CHANGELOG.md](CHANGELOG.md) in the same pull
request. The version number is changed only by a maintainer, when releasing.

## Where things are

| You want to | Look in |
| --- | --- |
| Change a word, or add a language | `firmware/src/core/lang.cpp`, [docs/LANGUAGES.md](docs/LANGUAGES.md) |
| Add an app or a driver | [docs/EXTENDING.md](docs/EXTENDING.md) |
| Understand the layers | [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) |
| Change what the owl feels | `firmware/src/core/owl_mind.*`, tested in `firmware/test/host_tests.cpp` |
| Talk to the device from a program | [docs/PROTOCOL.md](docs/PROTOCOL.md) |
| Bring it to another board | [docs/PORTING.md](docs/PORTING.md) |

## Before you open a pull request

- Keep each pull request to one change, and tell us what you tested it on (board, computer and
  phone). "Only on my computer, no device" is a fine answer.
- Run `python3 tools/check.py --quick`, or the whole thing if you changed the firmware.
- Put the logic in `core/`, where it can be tested without hardware, and the hardware in `hal/`.
- Keep words on the screen short and use the same terms phones use. Check each screen you changed
  with the `audit` command, in a dark theme and in the e-paper theme, so that no text overlaps or is
  cut off. If you add a word, add its translations, or open an issue asking for them.
- Colours come from the theme (`pal`, `SIGNAL`), never a literal, so every theme works.
- Do not include passwords, keys or personal file paths.
- Follow the style of the code around you. Comments say why, and are short. Add a new file or
  layer only when something needs it: a second use or a test.
- Write commit messages that say what changed and why, in the present tense.

## How we work

The [engineering handbook](docs/ENGINEERING.md) says what a review looks for, how we test, what we keep stable and why.
The decisions that shaped Owly are in [docs/adr](docs/adr/README.md): read the one you want to change first.

## Reviews

We read every pull request, usually within a few days. We may ask for changes; that is how we all
learn. Small, finished pull requests get merged fastest.

## What would help most

- Trying Owly on Windows, Linux and Android, and telling us what broke.
- Translations checked by someone who speaks the language.
- A simulator that runs in a browser ([docs/SIMULATOR.md](docs/SIMULATOR.md)).
- Bringing it to another board. If you have hardware you would like Owly to run on, open an issue.

## Behaviour

Be kind. [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) says the rest. Security problems go to
[SECURITY.md](SECURITY.md), not to a public issue.
