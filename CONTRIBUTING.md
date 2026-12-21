# Helping with Owly

## Build and test

    pip install -r tools/requirements.txt   # once, for the simulator
    python3 tools/check.py                  # everything a change has to pass
    python3 tools/check.py --quick          # the parts that take seconds

`check.py` builds the firmware with warnings treated as errors, runs static analysis, keeps the
firmware within its size limit, checks which layers include which, runs the tests and the example
programs, and looks for keys that should not be committed. GitHub runs the same command on every
pull request. To build and install on a device, use `cd firmware && pio run -t upload`.

`python firmware/tools/screenshots.py` retakes the pictures in `docs/images` with made-up content.

The tests ending in `_e2e.py` press buttons on a real device connected with USB. Stop the bridge
before you run them, and do not touch the screen while they are running.

## Before you open a pull request

- Keep each pull request to one change, and tell us what you tested it on (board, computer and
  phone).
- If you are building something new, [docs/EXTENDING.md](docs/EXTENDING.md) is the place to start.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains where code belongs. Code that touches the
  hardware goes in `firmware/src/hal/`.
- Keep words on the screen short and use the same terms phones use. Check each screen you changed
  with the `audit` command, in a dark theme and in the e-paper theme, so that no text overlaps or is
  cut off.
- Do not include passwords, keys or personal file paths.
- Follow the style of the code around you. Use comments to explain why, and keep them short. Add a
  new file or layer only when something needs it.

## What would help most

- Trying Owly on Windows, Linux and Android.
- Bringing it to another board (see [docs/PORTING.md](docs/PORTING.md)). If you have hardware you
  would like Owly to run on, open an issue.
