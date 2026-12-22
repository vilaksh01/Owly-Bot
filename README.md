<p align="center">
  <img src="docs/images/banner.svg" width="420" alt="Owly">
</p>

<h3 align="center">A pocket computer for people who build with coding agents.<br>It shows what your agents are doing, lets you approve them from across the desk,<br>and carries your phone's notifications, your music and your shortcuts.</h3>

<p align="center">
  <a href="LICENSE"><img alt="Apache-2.0" src="https://img.shields.io/badge/licence-Apache--2.0-2be35a"></a>
  <img alt="M5Stack Core2" src="https://img.shields.io/badge/hardware-M5Stack%20Core2-111114">
  <img alt="Built with PlatformIO" src="https://img.shields.io/badge/built%20with-PlatformIO-f5822a">
  <a href="CONTRIBUTING.md"><img alt="Pull requests welcome" src="https://img.shields.io/badge/pull%20requests-welcome-2be35a"></a>
</p>

<p align="center">
  <a href="#install"><b>Install</b></a> ·
  <a href="#with-claude-code"><b>With Claude Code</b></a> ·
  <a href="docs/FEATURES.md"><b>Features</b></a> ·
  <a href="docs/USER_GUIDE.md"><b>User guide</b></a> ·
  <a href="docs/ROADMAP.md"><b>Roadmap</b></a> ·
  <a href="#join-in"><b>Join in</b></a>
</p>

<p align="center">
  <img src="docs/images/demo.gif" width="560" alt="A coding agent works, asks for approval on Owly, and carries on once approved">
  <br><sub>The real screen of a real Owly, with made-up content: an agent works, asks, is approved, and carries on.</sub>
</p>

## What it is

Owly runs on the M5Stack Core2, a 320 x 240 touch screen with a battery, a motion sensor, a microphone and a speaker,
about the size of a deck of cards. It sits next to your keyboard and connects to your computer and your phone over
Bluetooth, and to your network over Wi-Fi. It does not need an account, and nothing leaves your devices except what you
ask for. Everything it runs is in this repository.

| | |
|---|---|
| **Agents** | Every Claude Code session at a glance: working, waiting for you, finished, stopped. Approve, deny or stop from the device, with the whole request in front of you |
| **Phone** | Notifications and calls from an iPhone, answered or cleared on Owly. Music and volume from any phone |
| **Computer** | Music titles and a seek bar, volume, lock, the clipboard, and a deck of keys that mean the right thing in the app in front |
| **Everyday** | Weather, cards you can scan, alarms, timers, a to-do list, notes that sync with a folder, voice notes, expenses, a calculator, a focus timer |
| **Play** | Owly becomes a game pad, a keyboard or a mouse, steered by tilting it |
| **Make** | Lua programs with hot reload over Bluetooth or Wi-Fi, a web editor, a simulator, an open message protocol |

## The screens

| | | | |
|:---:|:---:|:---:|:---:|
| ![Home](docs/images/home.png) | ![Home with agents working](docs/images/home-busy.png) | ![Agents](docs/images/agents.png) | ![Inbox](docs/images/inbox.png) |
| ![Weather](docs/images/weather.png) | ![Apps](docs/images/apps.png) | ![Settings](docs/images/settings.png) | ![The owl](docs/images/pet.png) |
| ![Cards](docs/images/cards.png) | ![Choosing a template](docs/images/cards-new.png) | ![A template, previewed before it becomes a card](docs/images/cards-preview.png) | ![A business card](docs/images/card.png) |
| ![A card with dots](docs/images/card-dots.png) | ![Calculator](docs/images/calc.png) | ![Clock](docs/images/clock.png) | ![Play](docs/images/play.png) |

<sub>These pictures use made-up content, so that nobody's messages are on show. On a real Owly the screens show your own.
They are taken from the device by [`firmware/tools/screenshots.py`](firmware/tools/screenshots.py), so they stay current.</sub>

## Install

You need an **M5Stack Core2** (the AWS edition also has lights on its sides), a USB-C cable and, optionally, a
microSD card (FAT32) for files, notes and screenshots.

**1. Put Owly on the board.** Install [PlatformIO](https://platformio.org/install/cli), then:

```sh
git clone https://github.com/vilaksh01/Owly-Bot && cd Owly-Bot/firmware
pio run -t upload          # about two minutes; the screen stays still while it installs
```

Or flash a ready-made image from the [releases page](https://github.com/vilaksh01/Owly-Bot/releases) (the
[user guide](docs/USER_GUIDE.md#install) shows how). Owly starts with a short setup.

**2. Connect your phone or computer.** Open its Bluetooth settings and choose your Owly. An iPhone asks whether Owly may
show its notifications; allow it.

**3. Install the bridge on your computer**, for agents, shortcuts and music titles. One step, once:

```sh
curl -fsSL https://github.com/vilaksh01/Owly-Bot/releases/latest/download/install-owly.sh | sh   # Mac, Linux
```

On Windows, run `install-owly.cmd` from the releases page, or choose **Use with your computer** on Owly's web page, which
picks the right one for your system. The installer checks what it downloads against a published checksum, asks before it
changes anything of yours, and finds your Owly.

**4. Check it.** `~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py doctor` (on Windows, the same with its own
paths in the installer's message) says what is working and how to fix what is not.

## With Claude Code

```sh
~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py install claude   # adds the hooks, keeping a backup of your settings
```

From then on every session shows on Owly. It knows when a session starts, runs a tool, asks for permission, finishes,
fails or is interrupted with Esc, when a helper starts and when the context is compacted.

- **Approve from across the desk.** A permission request appears on Owly with what it wants to do. Approve, deny, or leave it
  to the computer. A long or unreadable request is never approvable from the device: you see it where you can read it.
- **Answer its questions.** Multiple-choice questions come up as buttons.
- **Stop it, or tell it something**, without changing window.
- **Limits and tokens.** Your five-hour and seven-day usage for each account, and the tokens used, from Claude Code's own figures.
- **What it changed.** The files, the steps it took and the last commits for each session.
- **The keys that fit.** *New chat* opens a new Claude tab in an editor and clears the session in a terminal, on Mac,
  Windows and Linux. Your own tiles go in `~/.owly/actions.json`.

Codex, Aider and any other command line tool can report too: `owly.py send` and `owly.py wrap`. Agents that run on
a phone or a server can call the web API.

## Cards you can scan

Hold Owly out and let someone scan it. **Quick card** makes your business card in seconds if you forgot yours; **New**
lists over forty templates by occasion (work, events, personal, kids) and previews each before it becomes a card. Swipe
to flip through them, then **Use this**. Change anything afterwards: the layout, the text size, nine colours in a light or a
dark tone, a band, a stripe or dots, every word. The same screen makes a website, an email, a note, your token use, your
owl and your top tracks (counted on Owly, only while music really plays, and off in Settings).

Every code is dark on light, as large as the screen allows, and every number is kept whole.
[More in the user guide](docs/USER_GUIDE.md#cards).

## Fast, and built to stay up

- **Smooth by design.** Screens are drawn with flat colours and a handful of objects, and every page builds in under
  about 110 ms. Any page that takes more than 80 ms prints a line over USB, which is how Settings, Storage and Files, which
  each took a second because Arduino re-read the whole program from flash to learn its size, were found and fixed.
- **Frugal.** About 95 KB of internal RAM free at idle, with Bluetooth, the screen and the owl running, and a measured
  figure for every radio mode in [RELIABILITY.md](docs/RELIABILITY.md).
- **Crash-checked.** The logic is tested on a computer with address and undefined-behaviour sanitizers, and the firmware builds
  with warnings as errors and static analysis on every change.
- **Honest.** The microphone is off until you ask, nothing is made up (no history, no weather: the screen says so), and
  what is tried and what is not is listed in [FEATURES.md](docs/FEATURES.md).

## Automate

| | |
|---|---|
| **Tell Owly** | `owly.py notify` from a script, cron or CI; the web API with a PIN for Home Assistant, Shortcuts or `curl`; JSON lines over Bluetooth or USB |
| **Do something** | Tiles that press keys, open apps or run your own commands, different in an editor and in a terminal |
| **Lua apps** | Draw, touch, tilt, sound, lights, files, the web, your computer: a button that calls a webhook is ten lines |
| **Agents** | Hooks for Claude Code; `send` and `wrap` for anything else |

[Automation](docs/AUTOMATION.md) has the recipes and the [protocol](docs/PROTOCOL.md) the exact messages.

## What works with what

| | iPhone | Android | Mac | Windows | Linux |
|---|:---:|:---:|:---:|:---:|:---:|
| Music buttons | ✓ | ✓ | ✓ | ✓ | ✓ |
| Notifications and calls | ✓ | | | | |
| Agents and shortcuts | | | ✓ | ✓ | ✓ |
| Weather where this computer is | | | ✓ | ✓ | ✓ |
| Web page | ✓ | ✓ | ✓ | ✓ | ✓ |
| Game pad, keyboard and mouse (Play) | ✓ | ✓ | ✓ | ✓ | ✓ |

**We have tried Owly with an iPhone and a Mac.** The other columns are what the standards allow, not something we have
seen working. Notifications and calls work only with iPhones, because Apple lets accessories read them and other
systems need an app we have not built. If you try another system, please [tell us how it went](docs/TESTING.md): it
helps more than almost anything.

## Make it yours

Everything that can change, can: eleven themes with one accent, wallpapers and screensavers, ten languages, owl
clothes, cards, tiles, and Lua apps. Here is a whole app. Open Owly's web page, choose **Code**, **+ App**, paste it in
and press **Run**; edit and it is live a moment after you stop typing:

```lua
-- by: you
while true do
  local x, y = owly.tilt()
  owly.cls(0x000000)
  owly.disc(160 - x * 120, 105 + y * 80, 16, 0x2BE35A)
  owly.text(160, 190, "Tilt me", 0xFFFFFF, 2, true)
  owly.flip()
end
```

| I want to | Read |
|---|---|
| Learn to code, step by step | [Seven sketches](docs/learn/README.md) |
| Trigger things and automate | [Automation](docs/AUTOMATION.md) |
| Write a script, an app or a driver | [Extending](docs/EXTENDING.md) |
| Find my way around the code | [Architecture](docs/ARCHITECTURE.md), [engineering handbook](docs/ENGINEERING.md), [decisions](docs/adr/README.md) |
| Keep the look consistent, and know why | [Design guidelines](docs/DESIGN.md), [design files](design/) |
| Put Owly on another board | [Porting](docs/PORTING.md) |
| Talk to Owly from my own program | [Protocol](docs/PROTOCOL.md) |
| Fix something that does not work | [Troubleshooting](docs/TROUBLESHOOTING.md) |
| Everything else | [Documentation index](docs/README.md) |

`make check` runs everything a change has to pass: the logic tests, the bridge tests, a firmware build with warnings as
errors, static analysis, the layer rules, the fonts, the design files, the file headers, the documentation links and the web page.

## Where it is going

Install from the browser with nothing to set up, a community app index, plugin hooks in the bridge, block programming for
children, a GPS unit for a live place, more boards and a companion for Android. [The roadmap](docs/ROADMAP.md) says what
each needs; none of it is promised and any of it can be picked up by anyone. [How Owly reaches people](docs/DISTRIBUTION.md)
is the plan for getting it onto more desks.

## Join in

You do not need to know embedded programming. A small Lua app, a clearer sentence in these pages, a translation, or a
report that something broke on your laptop all help.

- Try Owly on Windows, Linux or Android and [tell us what happened](docs/TESTING.md).
- Show what you made in the [showcase](docs/SHOWCASE.md) and tell the [story](docs/STORIES.md), including the days nothing connected.
- Share a [program](docs/COMMUNITY.md) with your name on it, a wallpaper, a card template or a new mood for the owl.
- Bring Owly to a board you own, or add a peripheral.

Everyone who helps goes in [CONTRIBUTORS.md](CONTRIBUTORS.md). [CONTRIBUTING.md](CONTRIBUTING.md) explains how to start,
and we ask everyone to follow the [code of conduct](CODE_OF_CONDUCT.md). Security problems go to [SECURITY.md](SECURITY.md).

## Credits

Owly was started by Sumit ([vilaksh01](https://github.com/vilaksh01)) and is made better by everyone who contributes.
Put `-- by: your name` at the top of an app and Owly shows it under the app. [How credit works](docs/ATTRIBUTION.md).
Sumit is also on [Hackster](https://www.hackster.io/vilaksh01), [Devpost](https://devpost.com/vilaksh01),
[X](https://x.com/vilaksh01) and [LinkedIn](https://www.linkedin.com/in/sumit-kumar-343284199/).

## Licence

Owly is released under the [Apache-2.0 licence](LICENSE). It uses other people's work, listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The wallpapers are photographs from NASA. NASA is not connected
with this project.
