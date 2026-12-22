# Good first contributions

Each of these can be done without a device, or has a way to try it on your computer. Pick one, say
so in an issue so nobody does the same, and ask when you get stuck. Questions are welcome, and a
small pull request is better than a big one.

## Words and docs (no code)

- **Check a translation.** Read the table in `firmware/src/core/lang.cpp` in a language you speak
  and fix the words that no phone would say. See [LANGUAGES.md](LANGUAGES.md).
- **Add a language.** Dutch, Italian, Polish, Turkish, Vietnamese and Russian need no new fonts.
- **Proofread the [user guide](USER_GUIDE.md).** If a step did not work for you, it is a bug.
- **Try the installer** on Windows, Linux or Android and tell us what happened.

## Lua programs (a few lines each)

Programs run on a device, or on your computer with `python3 tools/simulate.py my-app.lua`.

- A **timer app** for cooking: tap to add a minute, a tone at the end.
- A **habit counter** that keeps its count after a restart.
- A **metronome** with the side lights.
- A **flashlight** with a choice of colours.
- A **Pomodoro** with the owl's moods.

Put it in `examples/`, keep it short, and add a line to [IDEAS.md](IDEAS.md). `tools/check.py`
runs every example in the simulator.

## Small firmware changes

- **A new screensaver** (`firmware/src/ui/saver.cpp`): follow one of the five that are there.
- **A new theme** (`firmware/src/ui/ui_kit.cpp`): one accent colour and neutrals.
- **A new owl mood** (`core/owl_mind.*`, `ui/owl_face.cpp`): the rules are tested on a computer in
  `firmware/test/host_tests.cpp`, so you can try it without hardware.
- **More emoji** (`tools/make_emoji.py`).
- **A new accessory** for the owl to wear (`core/pet_rules.h`).

## Bigger, and worth discussing first

- **A simulator in the browser** that runs the real screens and apps: see
  [SIMULATOR.md](SIMULATOR.md).
- **Indian scripts and Thai**, by shaping the fixed words ahead of time.
- **Android and iPhone companion features**: weather, maps, notification replies.
- **Another board**: [PORTING.md](PORTING.md).

If you are not sure where something belongs, read [ARCHITECTURE.md](ARCHITECTURE.md), then ask.
