<h1 align="center"><img src="docs/images/brand/pages/contributing.svg" alt="Helping with Owly" width="100%"></h1>

You are welcome here, whether this is your first pull request or your five-hundredth. You do not need the hardware for
most of it. Change things, break them, make something odd. You are credited for what you make (see [Credit](#credit)).

## Where to start

Pick one, say so in an issue so nobody does the same, and ask when you get stuck. A small pull request is better than a
big one.

Words and docs, no code:

- Check a translation. Read the table in `firmware/src/core/lang.cpp` in a language you speak and fix words that no
  phone would use ([LANGUAGES.md](docs/LANGUAGES.md)).
- Add a language. Dutch, Italian, Polish, Turkish, Vietnamese and Russian need no new fonts.
- Proofread the [user guide](docs/USER_GUIDE.md). If a step did not work for you, that is a bug.
- Try the installer on Windows, Linux or Android and tell us what happened ([TESTING.md](docs/TESTING.md)).

Lua programs, a few lines each, which run on a device or with `python3 tools/simulate.py my-app.lua`: a cooking timer, a
habit counter, a metronome with the side lights, a torch with a choice of colours, a pomodoro timer with the owl's moods.
Put it in `examples/`, keep it short, and `tools/check.py` will run it.

Small firmware changes: a screensaver (`firmware/src/ui/views/saver.cpp`), a theme (`firmware/src/core/look/theme.cpp`), an owl mood
(`core/owl/owl_mind.*`, `ui/owl_face.cpp`), more emoji (`tools/make_emoji.py`), something for the owl to wear
(`core/owl/pet_rules.h`).

Bigger, and worth talking about first: the simulator and the other items in the [roadmap](docs/ROADMAP.md), or
[another board](docs/PORTING.md). If you are not sure where something belongs, read
[ARCHITECTURE.md](docs/ARCHITECTURE.md), then ask.

## Build and test

    git clone https://github.com/vilaksh01/Owly-Bot && cd Owly-Bot
    pip install -r tools/requirements.txt   # once: the simulator, ruff and shellcheck
    python3 tools/check.py --quick          # a few seconds: logic tests, examples, layers, fonts
    python3 tools/check.py                  # everything a change has to pass (builds the firmware)

`check.py` builds the firmware with warnings as errors, runs static analysis, keeps the firmware within its size limit,
checks which layers include which, runs the tests and the example programs, checks that the language fonts have every
letter, and looks for keys that should not be committed. GitHub runs the same command on every pull request.

- Without a device: `sh firmware/test/run.sh` runs the logic on your computer.
- With one: `cd firmware && pio run -t upload`. Installing freezes the screen for about a minute.
- `python3 -m tools.pictures.screenshots` retakes the pictures in `docs/images` with made-up content.
- `make fuzz` gives the whole firmware messages meant to break it, on your computer, for a minute.
- `make device` presses the buttons of a real device over USB. Stop the bridge first and do not
  touch the screen while it runs.

## How a change gets in

`main` is always something that could be released. The creator commits to it directly for now
([why, and until when](GOVERNANCE.md#branches)). Every other change is a pull request:

1. Fork the repository (a maintainer branches in it) and start from the latest `main`.
2. Name the branch for the change: `fix/bridge-windows-path`, `feature/weather-hours`, `docs/install-android`.
3. Commit in small steps. The first line says what changed, in about 70 characters ("Fix the shuffle key on Android");
   the lines after it say why.
4. Run `python3 tools/check.py` and open a pull request against `main`. The template asks what you tried it on.
5. CI runs the same checks on macOS, Windows and Linux. A red check comes first: if it is not clear why, ask in the pull request.
6. A maintainer reviews. Answer comments by pushing more commits to the same branch.
7. When it is approved and green, it is squash-merged so `main` keeps one commit per change, and the branch is deleted. A change
   that is several steps worth keeping is merged as they are.

If a change is something users will notice, add a line to [CHANGELOG.md](CHANGELOG.md) in the same pull request. Only a
maintainer changes the version number, when releasing. We read every pull request, usually within a few days.

## Before you open a pull request

- Keep it to one change, and say what you tested it on (board, computer, phone). "Only on my computer, no device" is a fine answer.
- Put logic in `core/`, where it can be tested without hardware, and hardware in `hal/`.
- Keep words on the screen short and use the same terms phones use. Check each screen you changed with the `audit` command,
  in a dark theme and in the e-paper theme, so that no text overlaps or is cut off. A new word needs its translations, or an
  issue asking for them.
- Colours come from the theme (`pal`, `SIGNAL`), never a literal, so every theme works.
- Do not include passwords, keys or personal file paths.
- Follow the style of the code around you. Comments say why, and are short. Add a new file or layer only when something needs
  it: a second use or a test.

The [engineering notes](docs/ENGINEERING.md) say what a review looks for and what we keep stable. The reasons behind the big
choices are in [docs/DECISIONS.md](docs/DECISIONS.md); read the one you want to change first.

## Where things are

| You want to | Look in |
| --- | --- |
| Change a word, or add a language | `firmware/src/core/lang.cpp`, [docs/LANGUAGES.md](docs/LANGUAGES.md) |
| Add an app or a driver | [docs/EXTENDING.md](docs/EXTENDING.md) |
| Understand the layers | [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) |
| Change what the owl feels | `firmware/src/core/owl/owl_mind.*`, tested in `firmware/test/core/owl/owl_mind_test.cpp`; [docs/OWL.md](docs/OWL.md) |
| Talk to the device from a program | [docs/PROTOCOL.md](docs/PROTOCOL.md) |
| Bring it to another board | [docs/PORTING.md](docs/PORTING.md), [docs/HARDWARE.md](docs/HARDWARE.md) |

## Credit

Owly was started by Sumit (vilaksh01), and everyone who contributes is credited the same way.

| You made | Put your name |
|---|---|
| A Lua app or script | A comment at the top: `-- by: your name`. Owly shows it under the app in Settings > Apps |
| A change to the firmware, the bridge or the docs | Add yourself to [CONTRIBUTORS.md](CONTRIBUTORS.md) in your pull request |
| A big new file or rewrite | `SPDX-FileCopyrightText: 2027 Your Name` under the licence line in that file |
| A port, a fork, a case, a class | The table in [COMMUNITY.md](docs/COMMUNITY.md), and your own name in its Credits screen next to the others |

Owly is Apache-2.0: use it, change it, sell it. In return, keep the copyright notices in the files you pass on, include
`NOTICE`, and say what you changed. The creator's name is in `NOTICE`, the file headers, the Credits screen (Settings >
About), the start-up messages and `owly.py --version`. A fork that adds its own line beside them is how it is meant to be used.

"Owly" is this project's name. If you make a version that is very different and share it widely, a different name keeps people
from mixing the two up, and a line saying "based on Owly" is kind.

## Behaviour

Be kind. [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) says the rest. Security problems go to [SECURITY.md](SECURITY.md), not to a
public issue.

<!-- owly:footer -->
<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="README.md">Owly</a> &nbsp;·&nbsp; <a href="docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="CONTRIBUTING.md">Contribute</a></p>
