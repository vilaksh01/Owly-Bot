<h1 align="center"><img src="../docs/images/brand/pages/docs-extending.svg" alt="Building on Owly" width="100%"></h1>

There are four ways to add to Owly. The first needs no tools, and the last adds new hardware.

## A script (no build)

If you are new to programming, start with [seven short programs](learn/README.md).

Put a `.lua` file in `/owly/scripts` (a tool you run) or `/owly/apps` (a full screen in the
gallery) from the web page, the card, or **Scripts > New script** on Owly. The calls are listed
in the [user guide](USER_GUIDE.md#scripts-and-apps).

Without a device, `python3 tools/simulate.py my-app.lua` runs a program against a drawing of the screen
(`pip install -r tools/requirements.txt` first). `python3 tools/check.py` runs every file in `examples/` this way.

## The emulator

`python3 firmware/sim/build.py --run` builds the firmware for your computer and serves it at `http://127.0.0.1:8765`. It
needs a C++ compiler, SDL2 and the libraries (`pio run -d firmware -t envdump`). It builds on macOS and Linux.

| Works | Not there yet |
|---|---|
| Every screen, touch, swipes, the three circles | Bluetooth, Wi-Fi and the web page |
| The owl, its moods, the screensavers | Sound, the microphone and recordings |
| Lua apps, from `firmware/sim/build/card/owly/apps` | Tilt from a real sensor, Play mode |
| Side lights, messages, agent requests | Keeping settings after you close it |

The page shows Owly in three dimensions, on M5Stack's model of the case: drag beside the screen to turn it, and touch the
screen and circles as on the device. The firmware's own code draws everything. `firmware/sim/hardware.cpp` stands in for the radios and chips.

## Change how Owly looks

You need to build the firmware once ([README](../README.md#install)).

| To add | Where |
|---|---|
| A theme | A line in the table in `firmware/src/core/look/theme.cpp`: one accent and neutrals. Run `python3 tools/design.py` afterwards |
| An owl mood | Name it in `firmware/src/core/owl/owl_mind.h`, draw it in `firmware/src/ui/owl_face.cpp`. The rules are tested in `firmware/test/core/owl/owl_mind_test.cpp`. [OWL.md](OWL.md) lists the existing ones |
| A voice | The hoots are in `firmware/src/hal/owl_voice.cpp` |
| A wallpaper | A picture in `firmware/assets/walls` |
| Something for the owl to wear | `firmware/src/core/owl/pet_rules.h` and `drawWear` in `firmware/src/ui/kit/owl_drawing.cpp` |
| A screensaver | `firmware/src/ui/views/saver.cpp`: copy one of the five |
| Emoji | `tools/make_emoji.py` |

## An app in the firmware

1. `firmware/src/apps/name.cpp`:

       #include "apps/apps.h"
       #include "ui/fonts.h"
       #include "ui/ui_kit.h"

       static void build(lv_obj_t* screen) {
         lv_obj_align(label(screen, "Hello", &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 0);
         button(screen, "Go", 60, BOTTOM - KEY_H, 200, KEY_H, pal->accent, PAPER);
       }

       const App nameApp = {"Name", build, nullptr, nullptr, nullptr, nullptr, false};

2. `ui/app.h`: add `NAME` to `Page` before `PAGE_COUNT`.
3. `apps/apps.h`: declare `nameApp`. `apps/apps.cpp`: add `&nameApp` to the list, in the same position.
4. `apps/home.cpp`: add it at the end of `LAUNCHERS`, raise `CHOICES`, and give it a place in
   `PAGES`.
5. Open it over USB with `page N` and send `audit`.

Events from phones and computers arrive in `st` (`core/state.h`); set `live` (the seventh
field) to have the screen redrawn when they change. If that is often, add `update` as well: it changes only the words that differ, as
in `apps/remote.cpp`, and `test/emulator/test_updates.py` shows how to test it.

## Accessories and peripherals

Owly can be the screen and the face of something you build: a lamp, a door bell, a pan and tilt head, legs, a robot.

| Way | How it works | State |
|---|---|---|
| Over Wi-Fi | Your accessory has its own small web server (another ESP32 will do). A Lua app talks to it with `owly.get` and `owly.post` | Works today |
| Through your computer | A Lua app calls `owly.action("name")`, and the bridge runs the command you gave that name, which can drive anything plugged into the computer | Works today |
| Wired to Owly | A driver in C++ for a chip on the Grove port or the pins, as below | You write it |
| Wired, from Lua | Pins, I2C and servos straight from a Lua app, so an accessory needs no firmware build | Not built yet ([roadmap](ROADMAP.md)) |

M5Stack makes many plug-in units for the Grove port: sensors, motors, relays and more. Owly has no drivers for them yet,
and each one is a good first contribution.

For example, a button on Owly that waves an arm on another board:

    if owly.tapped() then owly.get("http://arm.local/wave") end

If you make one, show it in [COMMUNITY.md](COMMUNITY.md), with the wiring and the app.

## A driver for new hardware

Code that touches a pin or a chip goes in `firmware/src/hal/`, as a small header of plain
functions (see `hal/power.h`) with no screen or app code in it. Anything that must not block is
polled from `loop()` in `main.cpp`. Logic that needs no hardware goes in `core/`, with a test in
`firmware/test/core`.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
