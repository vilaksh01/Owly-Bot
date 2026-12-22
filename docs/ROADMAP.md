<h1 align="center"><img src="../docs/images/brand/pages/docs-roadmap.svg" alt="Roadmap" width="100%"></h1>

What we would like to build, roughly in the order we would build it. Nothing here is promised and nobody
owns it. If you want one of these, open an issue and say so. A half-finished draft pull request is welcome too: it
tells the next person that someone is already on it.

## Now: 1.1

The first public release. [FEATURES.md](FEATURES.md) lists what it does. What is left is mostly trying it on more
phones and computers: [TESTING.md](TESTING.md).

## Next

| What | Why | What it needs |
|---|---|---|
| Install from the browser | Flashing needs a toolchain today, and that is the biggest hurdle for a new owner | A page on GitHub Pages using ESP Web Tools (Web Serial, so Chrome or Edge). The release workflow has the image already; it has to publish it, with a manifest, from the same address as the page, because a browser only reads an image from there |
| `pipx install owly-bridge`, a Homebrew formula, winget | The bridge is a Python script | `bridge/pyproject.toml` is ready. Publish it to PyPI and add the formulas |
| Place from a phone | Owly has no GPS, and a phone cannot hand over its location over Bluetooth without an app | An Android companion, iOS Shortcuts recipes for the web API, or a page using Web Bluetooth |
| A GPS unit on the Grove port | A live place without a phone | A small driver in `hal/` and an NMEA reader in `core/`, which can be tested on a computer |
| A list of community apps | Finding and adding apps without hunting for links | `community/index.json` in this repository, and `owly.py market` to list and install from it, with the same "read it first" prompt as `owly.py add` |
| Plugins for the bridge | Notify yourself when a build fails, show a number from your server, answer your own buttons | A folder of small Python files the bridge loads, with `on_agent`, `on_connect` and `every(seconds)` |
| Accessories from Lua | Today a wired motor or sensor needs a firmware build | `owly.pin`, `owly.i2c` and `owly.servo`, limited to the Grove port so an app cannot upset the board, with the same calls in the simulator |
| Blocks for children | A way in before Lua | Blockly in the web page, writing the same Lua |
| Smaller builds | A build with fewer apps, for a kiosk or a classroom | Feature flags in `platformio.ini` |
| A simulator | Trying Owly without a Core2 | See below |

### The simulator

`python3 tools/simulate.py my-app.lua` runs a Lua program against a drawing of the screen, and
`firmware/test/run.sh` runs the firmware's logic on a computer. Neither runs the real screens. To do that:

1. Build `src/ui`, `src/apps`, `src/core` and LVGL for macOS, Windows and Linux. LVGL has an SDL driver, so the
   display is a window and the mouse is the touch screen.
2. Add stand-ins for the board in `firmware/sim/`: `String`, `millis()`, `Preferences` (a file), `SD` (a folder),
   the display, touch, motion sensor, speaker, lights and battery.
3. Add a panel that starts a fake music player, sends a notification or starts an agent that asks for approval, using the
   messages in [PROTOCOL.md](PROTOCOL.md).
4. Compile the same code with Emscripten, so it runs in a browser.
5. Point the `*_e2e.py` tests at it, so they run in CI without hardware.

The aim is the real firmware in a browser, on a laptop or a phone, not a lookalike: a 3D Core2 to turn around, with its
screen to touch, its three circles and side button, side lights that glow, sound, and sliders or the phone's own sensors for
tilt, shake and battery. The same stand-ins are where a virtual body would go: legs, hands and motors you can watch move and
program in Lua before any are soldered to a real Owly.

The firmware cannot build without the board libraries yet, because `ui/` and `apps/` still reach into `hal/` and
`net/`. [ARCHITECTURE.md](ARCHITECTURE.md) lists where. Each of those is a small change on its own, and a good way to start.

## Later

- Hindi, Tamil, Bengali and Thai. LVGL does not join these letters, so Owly's fixed words would be shaped on a
  computer and drawn as pictures, and text from a phone would show a placeholder ([LANGUAGES.md](LANGUAGES.md)).
- More boards ([PORTING.md](PORTING.md)).
- Peripherals, with a place in Lua for them: a servo head, a GPS, other Grove and Qwiic units.
- Small models on the chip (a wake word, a gesture) or on a second board.
- Album art on the player. An iPhone sends no pictures over Bluetooth, so a computer running the bridge would have to.
- Music lights that follow a computer's own sound. The microphone cannot hear headphones, so the bridge would send the beats.
- Map directions from a phone. An iPhone gives accessories nothing for this, so it needs an Android companion.
- Android's pairing pop-up (Fast Pair) and Apple's AirPods pop-up. Neither can be done in an open firmware: Google
  and Apple keep the keys.

## Things people have asked about

| Idea | Where it would start |
|---|---|
| A first programming screen for children: blocks, a pencil that draws, a robot to steer | Blockly in the web page, writing the [Lua](USER_GUIDE.md#scripts-and-apps) Owly already runs. The [seven sketches](learn/README.md) are the first lessons |
| Robots: wheels, a turret, a car that drives to you when an agent needs you | A driver per motor board in `hal/`, a few calls in Lua (`owly.motor`, `owly.servo`) and a steering screen like Play |
| Legs, a turning head, a nod when you approve | Servo boards on the Grove or Qwiic port, and a `Body` layer in `core/` that turns a mood into movement (the moods are in `core/owl_mind.h`) |
| Modules other people can share: sensors, a GPS, a display, a thermal camera | A plain-text description of each module (pins, bus, what it reads) beside its driver, so Owly can list what is attached |
| Machine learning | TensorFlow Lite Micro for small models, a second board on the Grove port for bigger ones, or the bridge running them on your computer |
| Many Owlys, each with a job | Owlys already meet over Bluetooth. Add a shared message on top of [PROTOCOL.md](PROTOCOL.md) |
| A torch, a small projector, a ring of lights | The side lights and the torch exist. A driver for the new light, and a place in the control panel |
| A Muse headband or other Bluetooth sensors | Owly would be the Bluetooth client. It is a peripheral today, so `net/ble.cpp` needs a tested change |
| Voice notes to anywhere | Transcribe with Whisper on a computer, then send the text on. The bridge needs a way to fetch a recording |
| Agents other than Claude Code | Any program can report with `owly.py send` or `owly.py wrap` ([USER_GUIDE](USER_GUIDE.md#agents)). A first-class entry needs a small adapter |

## How things get on this page

Open an issue with the "Idea" template and say who it is for. If people want it and it fits the
[design rules](DESIGN.md), it goes here and anyone can build it.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
