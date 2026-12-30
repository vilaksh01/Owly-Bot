<h1 align="center"><img src="../docs/images/brand/pages/docs-architecture.svg" alt="How the firmware is laid out" width="100%"></h1>

The code in `firmware/src` is arranged in layers, listed here from the bottom up. Include paths
start at `src`, for example `#include "core/state.h"`.

| Folder | Holds | May use |
| --- | --- | --- |
| `core/` | State, settings, storage (`storeRead`, `storeWrite`), lists, notes, text rules, calculator, translations, the owl's mind, the weather and place, cards, tilt-to-pointer maths, beat detection, PNG writing: no screen, no radio. Whatever needs no hardware lives here so `firmware/test/run.sh` can test it on a computer | `core` |
| `hal/` | The board: power, speaker, lights, vibration, microphone (and the beat listener), storage volumes, updates. **A port changes this folder and a pin table** ([PORTING.md](PORTING.md)) | `core` |
| `net/` | Bluetooth, Wi-Fi, the web page | `core`, `hal` |
| `services/` | Message handling, alarms and reminders, folder sync, apps sent from a computer, screenshots, Play mode: turns events into changes | `core`, `hal`, `net`, `ui`, `script` |
| `ui/` | Screens' shared parts: widgets, fonts, header, popups, finger paging, screensaver, wallpaper | `core`, `hal`, `net`, `services` |
| `apps/` | One file per app, named after it | everything above |
| `script/` | Lua and what scripts may reach | `core`, `hal`, `net` |

`main.cpp` only starts things and runs the loop. `console.cpp` holds the test commands typed over USB, one line each in a table.

## Adding a feature, in order

1. The rules and the words that need no hardware go in `core/`, with a test in `firmware/test/host_tests.cpp`
   (see `core/cards.cpp` and its tests for an example).
2. Anything that touches a pin or a chip goes in `hal/`, as plain functions.
3. The screen goes in `apps/` (an app) or `ui/` (a shared part), using `pal` and the grid in `ui/ui_kit.h`
   ([DESIGN.md](DESIGN.md)).
4. New words go through `core/lang.cpp` with their nine translations ([LANGUAGES.md](LANGUAGES.md)).
5. `make check` before you open the pull request.

## Adding an app

1. Write `apps/name.cpp` and define an `App` (title, build, tick, action, back, enter).
2. Declare it in `apps/apps.h`, add it to `Page`, and to `APPS_BY_PAGE` in `ui/ui.cpp`.
3. Add its launcher in `apps/home.cpp`.

Colours come from the theme (`pal`, `SIGNAL`): no literal colours in apps, so every theme works.
Check a new screen with the `audit` serial command; it names text that is cut off or overlaps.

`tools/check.py` enforces the table above. It keeps a list of the places that do not follow it yet,
and that list may only get shorter.

## Where the code does not follow this yet

- `hal/fx.cpp`, `net/ble.cpp` and `net/net.cpp` include `ui/` and `apps/` headers. They should
  report events and let `services/` decide what to show.
- `core/settings.cpp` includes `hal/power.h`.
- `ui/ui.cpp` is far too large: header, popups, sleep, the circles, screenshot and layout check
  should each be their own file.
- `script/script.cpp` mixes the Lua bindings with the bundled example scripts.
- The computer bridge is one file, `bridge/owly.py`, because the device hands it out as a single
  download. Splitting it needs a build step that joins it back up.

## Tests

`test/run.sh` tests the parts that do not need the hardware, on your computer.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
