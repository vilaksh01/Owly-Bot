# A simulator for everyone

Not everyone has a Core2. A simulator would let anyone try Owly on a laptop or a phone browser:
the same screens, the same apps, the owl, Settings, the Lua programs, and pretend agents, music and
notifications to play with.

This is a plan, not something that exists. It is a good project for someone who likes build
systems.

## What there is today

`python3 tools/simulate.py my-app.lua` runs a Lua program against a drawing of the screen. The
firmware's logic (calculator, folders, translations, the owl's mind) is built and tested on a
computer by `firmware/test/run.sh`. Neither runs the real screens.

## The plan

Build the firmware's screens and apps for a computer, with a small stand-in for each piece of
hardware, and show the result in a canvas.

1. **Native first.** Compile `src/ui`, `src/apps`, `src/core` and LVGL for macOS, Windows and Linux
   with SDL2 as the display and the mouse as the touch screen. LVGL already ships an SDL driver.
2. **Stand-ins for the board** in a new folder `firmware/sim/`: Arduino's `String`, `millis()`,
   `Preferences` (a file), `SD` (a folder), `M5.Display`, `M5.Touch` and the motion sensor (the
   mouse, or sliders in the page), the speaker (the browser's audio), the lights (ten dots drawn
   beside the screen), the battery (a slider).
3. **Pretend Bluetooth and Wi-Fi.** A panel to start a fake music player, send a notification,
   or start an agent that asks for approval, driving the same messages as the real bridge
   ([PROTOCOL.md](PROTOCOL.md)).
4. **WebAssembly.** The same build with Emscripten gives a page that runs in any browser, on a
   phone too, with nothing to install.
5. **Tests that use it.** The `*_e2e.py` tests press buttons on a device over USB; pointed at the
   simulator they could run in CI with no hardware.

The firmware does not yet build without the board libraries: the layers in
[ARCHITECTURE.md](ARCHITECTURE.md) list where `ui/` and `apps/` still reach into `hal/` and `net/`.
Each of those is a small, separate change that helps, and that is the way in.
