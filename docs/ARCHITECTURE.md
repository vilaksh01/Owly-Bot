<h1 align="center"><img src="../docs/images/brand/pages/docs-architecture.svg" alt="How the firmware is laid out" width="100%"></h1>

The code in `firmware/src` is arranged in layers, listed here from the bottom up. Include paths
start at `src`, for example `#include "core/state.h"`.

| Folder | Holds | May use |
| --- | --- | --- |
| `core/` | State, settings, storage (`storeRead`, `storeWrite`), lists, notes, text rules, calculator, translations, the owl's mind, the weather and place, cards, tilt-to-pointer maths, beat detection, PNG writing: no screen, no radio. Whatever needs no hardware lives here so `firmware/test/run.sh` can test it on a computer | `core` |
| `hal/` | The board: screen, touch, buttons, motion, clock chip, card, power, speaker, lights, vibration, microphone (and the beat listener), updates. Nothing else names a chip or the board's library, so **a port changes this folder** ([PORTING.md](PORTING.md)) | `core` |
| `net/` | Bluetooth, Wi-Fi and the time. Everything else uses `net/ble.h`; what is behind it is in `net/ble/` | `core`, `hal` |
| `services/` | Message handling, the web page, alarms and reminders, the owl's life, folder sync, apps sent from a computer, screenshots, Play mode: turns events into changes. It never uses the screen: `ui/` looks at what it says | `core`, `hal`, `net`, `script` |
| `ui/` | The shell (`ui.cpp`: navigation, the circles, sleep) and a file for each thing that lies over a page; widgets, fonts, header, finger paging, screensaver, wallpaper | `core`, `hal`, `net`, `services` |
| `apps/` | One file per app, named after it | everything above |
| `script/` | Lua and what scripts may reach | `core`, `hal`, `net` |

The two largest are grouped by topic. What everything uses stays at the top of `core/`: `state.h`, `settings.h`, `store.h` and `lang.h`.

| In `core/` | | In `ui/` | |
| --- | --- | --- | --- |
| `data/` | What you keep on Owly: messages, lists, notes, cards, the place and its weather | `kit/` | The design system in parts. Screens include `ui/ui_kit.h`, which has all of them |
| `look/` | Themes, colour, light, and the maths of what is drawn | `views/` | What lies over a page: pop-ups, panels, the screensaver, the keyboard |
| `music/` | What is playing, the history, the beat | `fonts/` | The fonts, made by `tools/make_fonts.py` |
| `owl/` | Its mind, its rules, and meeting other owls | | |
| `play/` | The mouse and the game pad | | |
| `text/` | Text that is made to fit, read or tidied | | |
| `update/` | The seal on an update | | |

`main.cpp` only starts things and runs the loop. `console.cpp` holds the test commands typed over USB, one line each in a table.

## Adding a feature, in order

1. The rules and the words that need no hardware go in `core/`, with a test beside the others in `firmware/test/core`
   (see `core/data/cards.cpp` and its tests for an example).
2. Anything that touches a pin or a chip goes in `hal/`, as plain functions.
3. The screen goes in `apps/` (an app) or `ui/` (a shared part), using `pal` and the grid in `ui/ui_kit.h`
   ([DESIGN.md](DESIGN.md)).
4. New words go through `core/lang.cpp` with their nine translations ([LANGUAGES.md](LANGUAGES.md)).
5. `make check` before you open the pull request.

## Adding an app

1. Write `apps/name.cpp` and define an `App` (title, build, tick, action, back, enter).
2. Add it to `Page` in `ui/app.h`, declare it in `apps/apps.h`, and add it to the list in `apps/apps.cpp`.
3. Add its launcher in `apps/home.cpp`.

Colours come from the theme (`pal`, `SIGNAL`): no literal colours in apps, so every theme works.
Check a new screen with the `audit` serial command; it names text that is cut off or overlaps.

`tools/check.py` enforces the table above, and that only `hal/` uses the board's library, with no exceptions. It reads the
`#include` lines and then the compiled files, because a low layer can declare a function that a high one supplies.

## How a lower layer reaches a higher one

It does not. `main.cpp` hands it what it needs when it starts:

| Starts | Is given |
| --- | --- |
| `uiBegin(APPS_LIST)` | The apps, and the few things the shell asks of them (`Apps` in `ui/app.h`) |
| `bleBegin({...})` | What to do with a line from a computer, a lost link and a message |
| `netBegin(WEB_PAGE)` | The web page, so that Wi-Fi knows nothing about it |
| `storeBegin(CARD)` | The drive that files are kept on |
| `scriptBegin(stayAwake)`, `fxBegin(uiWake)` | How to keep the screen on |
| `plainBegin(fontsDraw)` | Which characters the screen has a picture of |
| `screenshotsBegin(uiCapture)` | How to copy the screen |

News goes the other way round: a service keeps it and the screen asks. `st.toast`, `ringing()` and `friendsNews()` work like this.

## The computer side

`bridge/owly_bridge/` is a Python package. `cli.py` reads the command and loads only the module that carries it out, because a hook
runs on every step of an agent.

| Folder | What it does |
|---|---|
| `service/` | The part that keeps running. `daemon.py` passes messages between this computer and the device, `link.py` is the Bluetooth or USB line, `session.py` is one agent session from its first hook to its last, and `watch.py` has the loops that look at music, accounts, limits, weather and the computer itself |
| `agents/` | Coding agents: the hooks and what they report, transcripts, limits, questions, and adding the hooks to an agent's settings |
| `desk/` | Your own actions, key presses, music and games |
| the rest | One module for each command (`notes.py`, `place.py`, `doctor.py`, `mcp.py`...), and what they share: `system.py` for what differs between a Mac, Windows and Linux, `client.py` to talk to the service |

A hook is a short-lived program: it sends one line of JSON to the service on a local port and ends. `bridge/pack.py` makes the one
`owly.py` that people download ([decision 3](DECISIONS.md#3-the-computer-side-is-a-package-handed-out-as-one-file)).

## Who may change the state

`st`, `cfg` and `np` belong to `loop()`: only code called from it reads or changes them. The other tasks (Bluetooth, the lights,
sound, a Lua program, the panel) get what they need through a queue, an atomic or a short lock
([decision 9](DECISIONS.md#9-one-shared-state-touched-by-one-task)).

## Weak spots

- Every screen is laid out for 320 x 240 ([PORTING.md](PORTING.md)).

## Tests

`test/run.sh` tests the parts that do not need the hardware, on your computer.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
