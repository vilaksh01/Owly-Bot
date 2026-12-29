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
| `pipx install owly-bridge`, a Homebrew formula, winget | The bridge is a Python script | `bridge/pyproject.toml` is ready. Publish it to PyPI and add the formulas |
| Place from a phone | Owly has no GPS, and a phone cannot hand over its location over Bluetooth without an app | An Android companion, iOS Shortcuts recipes for the web API, or a page using Web Bluetooth |
| A GPS unit on the Grove port | A live place without a phone | A small driver in `hal/` and an NMEA reader in `core/`, which can be tested on a computer |
| A list of community apps | Finding and adding apps without hunting for links | `community/index.json` in this repository, and `owly.py market` to list and install from it, with the same "read it first" prompt as `owly.py add` |
| Plugins for the bridge | Notify yourself when a build fails, show a number from your server, answer your own buttons | A folder of small Python files the bridge loads, with `on_agent`, `on_connect` and `every(seconds)` |
| Apps from compiled languages | C, Rust or Zig for what Lua is too slow for | WebAssembly run by WAMR, in a box as Lua is, with the same `owly` calls. Installed as a file, so the firmware is not touched. First measure its speed and memory on the Core2. Toit was looked at too: it is a system of its own that takes the firmware's place, so it does not fit inside Owly |
| What an app may use | Before you add someone's app you read its code. A list of what it needs would be quicker | A line at the top such as `-- uses: web, microphone`, checked when the app runs, as Meta's gadget apps do |
| The Lua calls in one file | The guide, the simulator and what an AI app is told are kept in step by hand | One `api.json` that writes the reference, the simulator's list and the brief for AI apps, and a check that fails when they differ. Also an idea from Meta's gadget SDK |
| Muse on Owly itself | Today a Linux computer carries the connection | An encrypted link over Wi-Fi beside four Bluetooth ones needs internal memory, of which about 80 KB is free. Measure that first |
| Accessories from Lua | Today a wired motor or sensor needs a firmware build | `owly.pin`, `owly.i2c` and `owly.servo`, limited to the Grove port so an app cannot upset the board, with the same calls in the simulator |
| Blocks for children | A way in before Lua | Blockly in the web page, writing the same Lua |
| Smaller builds | A build with fewer apps, for a kiosk or a classroom | Feature flags in `platformio.ini` |
| A simulator | Trying Owly without a Core2 | See below |
| Agents that use Owly themselves | An agent could read its limits, set the owl's mood, or leave you a note or a card | `owly.py mcp`: a server for the Model Context Protocol that talks to the running bridge, added by you, never set up on its own |
| A voice note on a card | Say hello along with your details | A tap to play on the card screen, choosing a saved note or recording one, that stops when you leave |
| Passes and tickets | Hold out a boarding pass or a concert ticket | Cards with a date, a seat and a code that scans, kept on Owly |

### The simulator

`python3 firmware/sim/build.py --run` runs the real firmware and shows its screen in a browser
([what works](EXTENDING.md#the-emulator)). Still to build, in this order:

1. A build that runs inside the browser itself (Emscripten), so a phone or a laptop needs nothing installed.
2. A 3D Core2 to turn around, with glowing side lights.
3. Sound, tilt and shake (from a phone's own sensors), and pretend music and agents with more in them.
4. A virtual body: legs, hands and motors to program in Lua before any are soldered to a real Owly.
5. The `*_e2e.py` tests pointed at it, so they run in CI without hardware.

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
