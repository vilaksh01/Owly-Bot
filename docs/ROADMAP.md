# Roadmap

Where Owly is going. Nothing here is a promise or a date; it is the order we would work in, and
anything can be picked up by anyone. [IDEAS.md](IDEAS.md) has the small projects and what each one needs.

## Now: 1.1

The first public version. See [FEATURES.md](FEATURES.md). What is left before we call it settled is
mostly trying it on more phones and computers: [TESTING.md](TESTING.md).

## Next

| | Why | What it needs |
|---|---|---|
| **Install from the browser** | Flashing needs a toolchain today, which is the biggest wall for a new owner | ESP Web Tools page on GitHub Pages with the release image and a manifest: [DISTRIBUTION.md](DISTRIBUTION.md) |
| **`pipx install owly-bridge`**, a Homebrew formula, winget | The bridge is a Python script today | `bridge/pyproject.toml` is there; publish to PyPI, add the formulas |
| **Place from phones** | Owly has no GPS, and a phone cannot hand over its location over Bluetooth without an app | An Android companion (notification listener and location), iOS Shortcuts recipes for the web API, or a browser page using Web Bluetooth. Until then: type a city, or use the computer's own location |
| **A GPS unit** on the Grove port | Real live place with no phone | A small driver in `hal/` and an NMEA reader in `core/` (tested on a computer) |
| **A community app index** | Find and add apps without hunting for links | A `community/index.json` in this repository and `owly.py market` to list and install from it, with the same "read it first" prompt as `owly.py add` |
| **Plugin hooks in the bridge** | Notify yourself when a build fails, show a number from your server, answer your own buttons | A folder of small Python files the bridge loads, with `on_agent`, `on_connect` and `every(seconds)` |
| **Block programming** | A way in for children before Lua | Blockly in the web page that writes the same Lua |
| **Flavour builds** | A build with fewer apps, a kiosk, a classroom | Feature flags in `platformio.ini` environments |

## Later

A whole-device simulator ([SIMULATOR.md](SIMULATOR.md)); Hindi, Tamil, Bengali and Thai
([LANGUAGES.md](LANGUAGES.md)); more boards ([PORTING.md](PORTING.md)); peripherals (a servo head,
a GPS, a sensor, other Grove and Qwiic units) with a place in Lua for them; small on-device or
second-processor models (a wake word, a face to follow); Android's pairing pop-up (Fast Pair); album
art; music lights that follow a computer's own sound; navigation from a phone's maps, which needs an
Android companion because iPhone gives accessories nothing of it.

## The long view

Owly is a small, friendly computer with a face. Here is what we hope people grow it into. None of it is built;
all of it is open, and each line says where it would begin.

| Dream | Where it begins |
|---|---|
| **A first programming screen for children**: blocks you snap together, a pencil that draws, a robot you steer | Blockly in the web page, writing the [Lua](USER_GUIDE.md#scripts-and-apps) Owly already runs. The [seven sketches](learn/README.md) are the lessons to turn into blocks |
| **Robots**: wheels, a turret, a car that drives to you when an agent needs you | A driver per kind of motor board in `hal/`, a small set of calls in Lua (`owly.motor`, `owly.servo`), and a Play-mode style steering screen |
| **Legs, hands and expressive motion**: the owl turns its head, flaps, nods when you approve | Servo boards on the Grove or Qwiic port, a `Body` layer in `core/` that turns a mood into movements (the moods are already in `core/owl_mind.h`), and a simulator that shows the same motion |
| **Add-ins people can share**: sensors, a GPS, a display, a thermal camera, a speaker, "hats" that sit on top | A plain-text description of a module (pins, bus, what it reads) next to its driver, so Owly can list what is attached and give Lua a name for it |
| **More boards**: other M5Stack models, ESP32-S3 boards, a Raspberry Pi Pico W, your own PCB | [PORTING.md](PORTING.md): only `hal/` and a pin table change |
| **Machine learning and AI**: a wake word, a gesture, a face to follow, a tiny language model | TensorFlow Lite Micro for small models on the chip; a second board over the Grove port for bigger ones; or the bridge running them on your computer and sending Owly the answer |
| **A collection**: many Owlys, each with a job, talking to one another and to a computer | Owlys already meet one another over Bluetooth; give them a shared message on top of [PROTOCOL.md](PROTOCOL.md) |
| **Light and projection**: a torch, a pico projector, a ring of lights that shows state | The side lights and the torch are already there; a driver for the new light, and a place in the control panel |

If one of these is yours, open an issue and say so. A half-built thing in a draft pull request is welcome: it
tells the next person that someone is already on it.

## How things get on this page

Open an issue with the "Idea" template and say who it is for. If people want it and it fits the
[design rules](DESIGN.md), it goes here, and anyone can build it.
