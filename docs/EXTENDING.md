# Building on Owly

There are four ways to add to Owly. The first needs no tools, and the last adds new hardware.

## A script (no build)

If you are new to programming, start with [seven short programs](learn/README.md).

Put a `.lua` file in `/owly/scripts` (a tool you run) or `/owly/apps` (a full screen in the
gallery) from the web page, the card, or **Scripts > New script** on Owly. The calls are listed
in the [user guide](USER_GUIDE.md#scripts-and-apps).

Without a device, `python3 tools/simulate.py my-app.lua` runs a program against a drawing of the screen
(`pip install -r tools/requirements.txt` first). `python3 tools/check.py` runs every file in `examples/` this way.

## Change how Owly looks

You need to build the firmware once ([README](../README.md#install)).

| To add | Where |
|---|---|
| A theme | A line in the table in `firmware/src/ui/ui_kit.cpp`: one accent and neutrals. Run `python3 tools/design.py` afterwards |
| An owl mood | Name it in `firmware/src/core/owl_mind.h`, draw it in `firmware/src/ui/owl_face.cpp`. The rules are tested in `firmware/test/host_tests.cpp`. [OWL.md](OWL.md) lists the existing ones |
| A voice | The hoots are in `firmware/src/hal/owl_voice.cpp` |
| A wallpaper | A picture in `firmware/assets/walls` |
| Something for the owl to wear | `firmware/src/core/pet_rules.h` and `drawWear` in `firmware/src/ui/ui_kit.cpp` |
| A screensaver | `firmware/src/ui/saver.cpp`: copy one of the five |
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

2. `apps/apps.h`: add `NAME` to `Page` before `PAGE_COUNT`, and declare `nameApp`.
3. `ui/ui.cpp`: add `&nameApp` to `APPS_BY_PAGE`, in the same position.
4. `apps/home.cpp`: add it at the end of `LAUNCHERS`, raise `CHOICES`, and give it a place in
   `PAGES`.
5. Open it over USB with `page N` and send `audit`.

Events from phones and computers arrive in `st` (`core/state.h`); set `live` (the last field) to
have the screen redrawn when they change.

## A driver for new hardware

Code that touches a pin or a chip goes in `firmware/src/hal/`, as a small header of plain
functions (see `hal/power.h`) with no screen or app code in it. Anything that must not block is
polled from `loop()` in `main.cpp`. Logic that needs no hardware goes in `core/`, with a test in
`firmware/test/host_tests.cpp`.
