<p align="center">
  <img src="docs/images/banner.svg" width="420" alt="Owly">
</p>

<h3 align="center">A small desk companion with an owl on it.<br>It shows what your coding agents are doing and lets you answer them,<br>and it carries your phone's notifications, your music and your shortcuts.</h3>

<p align="center">
  <a href="LICENSE"><img alt="Apache-2.0" src="https://img.shields.io/badge/licence-Apache--2.0-2be35a"></a>
  <img alt="M5Stack Core2" src="https://img.shields.io/badge/hardware-M5Stack%20Core2-111114">
  <img alt="Built with PlatformIO" src="https://img.shields.io/badge/built%20with-PlatformIO-f5822a">
  <a href="CONTRIBUTING.md"><img alt="Pull requests welcome" src="https://img.shields.io/badge/pull%20requests-welcome-2be35a"></a>
</p>

<p align="center">
  <a href="#install"><b>Install</b></a> ·
  <a href="#coding-agents"><b>Coding agents</b></a> ·
  <a href="#cards-you-can-scan"><b>Cards</b></a> ·
  <a href="#hardware"><b>Hardware</b></a> ·
  <a href="docs/FEATURES.md"><b>Features</b></a> ·
  <a href="docs/USER_GUIDE.md"><b>User guide</b></a> ·
  <a href="#join-in"><b>Join in</b></a>
</p>

<p align="center">
  <img src="docs/images/demo.gif" width="560" alt="A tour of the Agents screens: the session list, the steps an agent took, the files it changed, steering it, approving a request, answering a question, limits and shortcuts">
  <br><sub>The real screen of a real Owly. Each picture is a capture from the device.</sub>
</p>

## What it is

Owly runs on the M5Stack Core2, a 320 x 240 touch screen with a battery, a motion sensor, a microphone and a speaker, about
the size of a deck of cards. It sits by your keyboard and talks to your computer and your phone over Bluetooth, and to your
network over Wi-Fi. It needs no account, and nothing leaves your devices except what you ask for. Everything it runs is in
this repository.

| | |
|---|---|
| Agents | Every Claude Code session at a glance: working, waiting for you, finished, stopped. Approve, deny, steer or stop from the device |
| Phone | Notifications and calls from an iPhone, answered or cleared on Owly. Music and volume from any phone |
| Computer | Music titles and a seek bar, volume, lock, the clipboard, and a deck of keys that change with the app in front |
| Every day | Weather, cards you can scan, alarms, timers, a to-do list, notes, voice notes, expenses, a calculator, a focus timer |
| The owl | A face with 23 moods that reacts to your agents, your music, the battery, the time of day and how it is held |
| Play | A game pad, a keyboard or a mouse, steered by tilting it |
| Make | Lua programs with hot reload over Bluetooth or Wi-Fi, a web editor, a simulator, an open message protocol |

## Install

You need an **M5Stack Core2** (the AWS edition also has lights on its sides), a USB-C cable and, if you like, a microSD card
(FAT32) for files, notes and screenshots. [Hardware](docs/HARDWARE.md) has the details.

**1. Put Owly on the board.** Install [PlatformIO](https://platformio.org/install/cli), then:

```sh
git clone https://github.com/vilaksh01/Owly-Bot && cd Owly-Bot/firmware
pio run -t upload          # about two minutes; the screen stays still while it installs
```

Or flash a ready-made image from the [releases page](https://github.com/vilaksh01/Owly-Bot/releases) (the
[user guide](docs/USER_GUIDE.md#install) shows how). Owly starts with a short setup.

**2. Connect your phone or computer.** Open its Bluetooth settings and choose your Owly. An iPhone asks whether Owly may show
its notifications; allow it.

**3. Install the bridge on your computer.** It is needed for agents, shortcuts and music titles. Run this once:

```sh
curl -fsSL https://github.com/vilaksh01/Owly-Bot/releases/latest/download/install-owly.sh | sh   # Mac, Linux
```

On Windows, run `install-owly.cmd` from the releases page, or choose **Use with your computer** on Owly's web page, which picks
the right one for your system. The installer checks what it downloads against a published checksum, asks before it changes
anything of yours, and finds your Owly.

**4. Check it.** `~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py doctor` (on Windows, the same with the paths in the
installer's message) says what is working and how to fix what is not.

## Coding agents

Add the hooks once, and every Claude Code session shows up on Owly. The command keeps a backup of your settings:

```sh
~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py install claude
```

Owly knows when a session starts, runs a tool, asks for permission, finishes, fails, or is interrupted with Esc, and when a
helper starts or the context is compacted.

| Sessions | The steps it took | Files it changed | Commits |
|:---:|:---:|:---:|:---:|
| ![The session list: the one working now, then the idle ones](docs/images/claude-now.png) | ![The steps a session took, newest first](docs/images/claude-chain.png) | ![The files changed, with lines added and removed](docs/images/claude-files.png) | ![The last commits](docs/images/claude-commits.png) |

| Steer it | Send a message | Approve a request | Answer a question |
|:---:|:---:|:---:|:---:|
| ![Stop, steer, recap, copy the reply, open the project, notify me](docs/images/claude-actions.png) | ![Preset messages and one you type yourself](docs/images/claude-steer.png) | ![A permission request shown in full](docs/images/claude-ask.png) | ![A multiple-choice question as buttons](docs/images/claude-question.png) |

| Limits | Shortcuts |
|:---:|:---:|
| ![Five-hour and weekly use for each account](docs/images/claude-limits.png) | ![Keys that fit the app in front](docs/images/claude-keys.png) |

- **Approve from across the desk.** A permission request appears with what it wants to do. Approve it, deny it, or leave it to
  the computer. A request that is too long to read in full is never approvable from the device. You see it where you can read it.
- **Answer questions.** A multiple-choice question comes up as buttons.
- **Steer or stop.** Send a ready-made message (run the tests, keep it simple), type your own, ask for a recap, or stop the
  run. Stop asks twice.
- **See the work.** The steps it took, the files it changed with lines added and removed, and the last commits, for each session.
- **Limits.** Your five-hour and weekly use for each account, from Claude Code's own figures.
- **Shortcuts.** *New chat* opens a new Claude tab in an editor, or clears the session in a terminal, on Mac, Windows and
  Linux. Your own keys go in `~/.owly/actions.json`.

Codex, Aider and any other command-line tool can report too, with `owly.py send` and `owly.py wrap`. Agents on a phone or a
server can call the web API.

## Your phone

| Inbox | Home, with agents working |
|:---:|:---:|
| ![Notifications from a phone](docs/images/inbox.png) | ![Home, with agents working](docs/images/home-busy.png) |

An iPhone's notifications and calls arrive on Owly, and you can answer or clear them there. Music works with any phone:
title, a seek bar, volume, skip, and shuffle and repeat when the player offers them. The side lights follow the song. With the
microphone turned on they follow the beat, and Owly keeps only a level, never the sound.

## Cards you can scan

| Cards | Choose a template | Preview it first | Your card |
|:---:|:---:|:---:|:---:|
| ![Your cards](docs/images/cards.png) | ![Templates by occasion](docs/images/cards-new.png) | ![A template, previewed before it becomes a card](docs/images/cards-preview.png) | ![A finished business card](docs/images/card.png) |

Hold Owly out and let someone scan it. **Quick card** makes your business card in seconds if you forgot yours. **New** lists
over forty templates by occasion (work, events, personal, kids) and previews each before it becomes a card: swipe to flip
through them, then **Use this**. Afterwards you can change the layout, the text size, the colour (nine hues, in a light or a
dark tone), a band, a stripe or dots, and every word. The same screen makes a website, an email, a note, your token use, your
owl and your top tracks. Top tracks are counted on Owly only while music really plays, and you can turn that off in Settings.

Every code is dark on light and as large as the screen allows, and a phone number is never broken in the middle.
[More in the user guide](docs/USER_GUIDE.md#cards).

## Every day, and the owl

| Weather | Clock | Calculator | The owl |
|:---:|:---:|:---:|:---:|
| ![Weather for the place you set](docs/images/weather.png) | ![Clock, alarms and timers](docs/images/clock.png) | ![Calculator](docs/images/calc.png) | ![The owl and its things](docs/images/pet.png) |

Weather needs a place, which you type on Owly and a computer looks up, or which the bridge takes from your computer. There are
also a to-do list, notes that stay in step with a folder, voice notes, expenses and a focus timer. The owl has 23 moods.
[OWL.md](docs/OWL.md) shows every face and what brings it out.

![Every face the owl makes](docs/images/owl-faces.png)

## Play

<img src="docs/images/play.png" width="320" align="right" alt="Play: game pad, keyboard or mouse">

Owly restarts as a separate Bluetooth device and becomes a game pad, a keyboard or a mouse. Lean it to move, press a key to
click, and use a finger on the screen to scroll. It keeps its own pairings, apart from your usual ones.

<br clear="right">

## Make it yours

Eleven themes with one accent colour each, wallpapers and screensavers, ten languages, clothes for the owl, cards, tiles and
Lua apps.

| Apps | Settings | Home |
|:---:|:---:|:---:|
| ![The apps, in folders](docs/images/apps.png) | ![Settings](docs/images/settings.png) | ![Home](docs/images/home.png) |

Here is a whole app. Open Owly's web page, choose **Code**, **+ App**, paste it in and press **Run**. Edit it, and it is live a
moment after you stop typing:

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
| Write a script, an app, a theme or a driver | [Extending](docs/EXTENDING.md) |
| Find my way around the code | [Architecture](docs/ARCHITECTURE.md), [how we work](docs/ENGINEERING.md), [decisions](docs/DECISIONS.md) |
| Keep the look consistent | [Design guidelines](docs/DESIGN.md), [design files](design/) |
| Put Owly on another board | [Porting](docs/PORTING.md), [Hardware](docs/HARDWARE.md) |
| Talk to Owly from my own program | [Protocol](docs/PROTOCOL.md) |
| Fix something that does not work | [Troubleshooting](docs/TROUBLESHOOTING.md) |
| Everything else | [Documentation index](docs/README.md) |

## Automate

| | |
|---|---|
| Tell Owly | `owly.py notify` from a script, cron or CI. The web API, with a PIN, for Home Assistant, Shortcuts or `curl`. JSON lines over Bluetooth or USB |
| Do something | Tiles that press keys, open apps or run your own commands, and differ between an editor and a terminal |
| Lua apps | Draw, touch, tilt, sound, lights, files, the web and your computer. A button that calls a webhook is ten lines |
| Agents | Hooks for Claude Code, and `send` and `wrap` for anything else |

[Automation](docs/AUTOMATION.md) has recipes, and the [protocol](docs/PROTOCOL.md) lists the exact messages.

## Hardware

Owly runs on an off-the-shelf M5Stack Core2. There is nothing to solder. You need the board, a USB-C cable that carries data,
and optionally a microSD card.

| Board | Status |
|---|---|
| Core2 for AWS | What Owly is developed and tried on |
| Core2 v1.0, v1.1, v1.3 | Expected to work, not tried |
| Other boards | [Porting guide](docs/PORTING.md) |

[Hardware](docs/HARDWARE.md) says what each part of the board does for Owly, how to flash it, and what has not been tried.

## What works with what

| | iPhone | Android | Mac | Windows | Linux |
|---|:---:|:---:|:---:|:---:|:---:|
| Music buttons | ✓ | ✓ | ✓ | ✓ | ✓ |
| Notifications and calls | ✓ | | | | |
| Agents and shortcuts | | | ✓ | ✓ | ✓ |
| Weather where this computer is | | | ✓ | ✓ | ✓ |
| Web page | ✓ | ✓ | ✓ | ✓ | ✓ |
| Game pad, keyboard and mouse (Play) | ✓ | ✓ | ✓ | ✓ | ✓ |

We have tried Owly with an iPhone and a Mac only. The other columns are what the standards allow, not something we have seen
working. Notifications and calls work only with iPhones, because Apple lets accessories read them and other systems need an app
we have not built. If you try another system, please [tell us how it went](docs/TESTING.md).

## Built to stay up

- Screens are drawn with flat colours and a handful of objects. Most pages build in under 80 ms. The busiest, Settings and
  Agents, take about 110 to 120 ms, and any page over 80 ms prints a line over USB. That is how Settings, Storage and Files, which took a second each because Arduino
  re-read the whole program from flash to learn its size, were found and fixed.
- About 95 KB of internal RAM is free at idle, with Bluetooth, the screen and the owl running. [RELIABILITY.md](docs/RELIABILITY.md)
  has a figure for every radio mode.
- The logic is tested on a computer with address and undefined-behaviour sanitizers. The firmware builds with warnings as errors
  and static analysis on every change.
- The microphone is off until you ask. Nothing is made up: with no history or no weather, the screen says so.
  [FEATURES.md](docs/FEATURES.md) lists what has been tried and what has not.

## Where it is going

Install from the browser, a list of community apps, plugins for the bridge, blocks for children, a GPS unit, more boards and an
Android companion. The [roadmap](docs/ROADMAP.md) says what each one needs. None of it is promised, and anyone can pick it up.

## Join in

You do not need to know embedded programming. A small Lua app, a clearer sentence in these pages, a translation, or a report
that something broke on your laptop all help.

- Try Owly on Windows, Linux or Android and [tell us what happened](docs/TESTING.md).
- Show what you made in the [community page](docs/COMMUNITY.md), and tell how it went, including the days nothing connected.
- Share a program with your name on it, a wallpaper, a card template or a new mood for the owl.
- Bring Owly to a board you own, or add a peripheral.

Everyone who helps goes in [CONTRIBUTORS.md](CONTRIBUTORS.md). [CONTRIBUTING.md](CONTRIBUTING.md) explains how to start, and we
ask everyone to follow the [code of conduct](CODE_OF_CONDUCT.md). Security problems go to [SECURITY.md](SECURITY.md).

## Credits

Owly was started by Sumit ([vilaksh01](https://github.com/vilaksh01)) and is made better by everyone who contributes. Put
`-- by: your name` at the top of an app and Owly shows it under the app ([how credit works](CONTRIBUTING.md#credit)). Sumit is
also on [Hackster](https://www.hackster.io/vilaksh01), [Devpost](https://devpost.com/vilaksh01),
[X](https://x.com/vilaksh01) and [LinkedIn](https://www.linkedin.com/in/sumit-kumar-343284199/).

## Licence

Owly is released under the [Apache-2.0 licence](LICENSE). It uses other people's work, listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The wallpapers are photographs from NASA. NASA is not connected with this
project.
