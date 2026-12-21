# Working on Owly with a coding agent

This file is for coding agents such as Claude Code, Copilot, Cursor, opencode and Codex. They
follow the same rules as people do, described in [CONTRIBUTING.md](CONTRIBUTING.md).

## Map

- `firmware/src`: the device. Layers and what may use what: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
- `bridge/owly.py`: the computer side. One file on purpose; the device hands it out.
- `test/`: bridge tests, and `*_e2e.py` which press a real device over USB.
- Adding a script, an app or a driver: [docs/EXTENDING.md](docs/EXTENDING.md).
- Another board: [docs/PORTING.md](docs/PORTING.md). Messages: [docs/PROTOCOL.md](docs/PROTOCOL.md).

## Check your work

    python3 tools/check.py            # everything a change has to pass
    python3 tools/check.py --quick    # without building the firmware

To try a Lua app on a connected Owly, over Bluetooth, with the bridge running:

    python3 bridge/owly.py watch my-app.lua --once    # prints the error and line if it has one

With a device on USB you can see and press the screen: `texts`, `touch X Y`,
`drag X1 Y1 X2 Y2`, `page N`, `shot`, `audit`. Send `audit` on every screen you change.

## Rules that are easy to miss

- Opening the serial port restarts the device, and installing freezes its screen for a minute.
  Ask or say so first.
- `demo` clears the user's own content from the screen before any screenshot.
- Colours come from the theme (`pal`, `SIGNAL`). Keys keep to the grid in `ui/ui_kit.h`
  (`MARGIN`, `BOTTOM`, `KEY_H`).
- Words on screen are short and use the terms phones use.
- Comments say why, briefly. No new layer or file without a second use or a test.
