<p align="center">
  <img src="docs/images/renders/hero.webp" width="100%" alt="Three Owlys at work: approving a coding agent, choosing a colour for the torch, and lights moving with the music">
</p>

<h1 align="center"><img src="docs/images/brand/words/owly-colour.svg" width="190" alt="Owly"></h1>

<h3 align="center">A little owl that lives on your desk.</h3>

<p align="center">
  <a href="https://vilaksh01.github.io/Owly-Bot/install/"><img alt="Install from your browser" src="https://img.shields.io/badge/Install%20from%20your%20browser-F0342B?style=for-the-badge"></a>
  <a href="#join-the-flock"><img alt="Join in" src="https://img.shields.io/badge/Join%20in-8B5CF6?style=for-the-badge"></a>
  <a href="LICENSE"><img alt="Apache-2.0 licence" src="https://img.shields.io/badge/licence-Apache--2.0-4CC38A?style=for-the-badge"></a>
  <a href="docs/HARDWARE.md"><img alt="M5Stack Core2" src="https://img.shields.io/badge/M5Stack-Core2-1E8BFF?style=for-the-badge"></a>
</p>

<p align="center">
  <a href="#write-an-app-while-it-runs"><b>Live coding</b></a> &nbsp;·&nbsp;
  <a href="#your-coding-agents"><b>Agents</b></a> &nbsp;·&nbsp;
  <a href="#your-pet"><b>Pet</b></a> &nbsp;·&nbsp;
  <a href="#your-phone"><b>Phone</b></a> &nbsp;·&nbsp;
  <a href="#cards-you-can-scan"><b>Cards</b></a> &nbsp;·&nbsp;
  <a href="#your-browser-is-the-remote"><b>Web</b></a> &nbsp;·&nbsp;
  <a href="#make-it-yours"><b>Make it yours</b></a> &nbsp;·&nbsp;
  <a href="docs/USER_GUIDE.md"><b>User guide</b></a> &nbsp;·&nbsp;
  <a href="docs/ROADMAP.md"><b>Roadmap</b></a>
</p>

Owly is a small gadget with a touch screen and an owl inside it. It blinks at you, gets sleepy at night and goes dizzy if you
shake it. It also makes itself useful. It tells you when your phone rings, changes the song, holds your business card up
for someone to scan, and lets you know when the AI helper writing your code needs an answer.

<p align="center">
  <a href="https://www.youtube.com/watch?v=Ok2RIjve-gs">
    <img src="docs/images/video-cover.jpg" width="560" alt="Owly, a tiny OS for your desk pet: watch it on YouTube">
  </a>
  <br>
  <a href="https://www.youtube.com/watch?v=Ok2RIjve-gs">▶ Watch the video</a>
</p>

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Write an app while it runs

<p align="center">
  <img src="docs/images/live-reload.webp" width="100%" alt="A few lines of Lua being changed, and the app on Owly's screen changing with them">
</p>

Type, pause, and Owly is already running it. There is nothing to compile and nothing to install again. If you make a mistake,
it shows you the line and the last version that worked keeps running.

- **In a browser**, on a computer or a phone: open Owly's own page, choose **Code** and tick **Live**.
- **In your own editor**: `python3 bridge/owly.py watch ball.lua` sends the file each time you save.
- **Without an Owly**: `python3 tools/simulate.py ball.lua` runs it on your computer.

An app is one small Lua file. It can draw, read touch and tilt, make sounds, light the sides, keep things on the card and call a web
address. It can't break Owly: it runs in a box of its own, and Back always gets you out.
[Seven short lessons](docs/learn/README.md) · [Everything an app can call](docs/EXTENDING.md)

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your coding agents

<p align="center">
  <img src="docs/images/renders/agents.jpg" width="100%" alt="The steps an agent took, a permission request, and usage limits">
</p>

Say you have asked Claude Code to fix a bug, and you go to make tea. A few minutes later Owly hoots. Claude wants to run
a command and is waiting for you. You read it on the little screen, hold **Approve** for a moment, and carry on with your tea.

<p align="center">
  <img src="docs/images/edge-light.webp" width="520" alt="Light flows round the screen while an agent works, breathes when it asks, and rises in green when you approve">
</p>

One light runs round the screen and on through the lights on its sides, so you know how things stand from across the room. It
flows while an agent works, breathes when it needs you, and answers in green or red.

From Owly you can:

- say yes or no when it asks permission (if the request is too long to read on the screen, answer it at the computer)
- pick an answer when it asks you a question
- send it a message, ask how it is getting on, or tell it to stop
- see which files it changed and how much of your usage is left

<details>
<summary><b>See all the agent screens</b></summary>
<br>

<table>
<tr><td align="center" width="33%"><img src="docs/images/claude-now.png" width="240" alt="The session list"><br><sub>Sessions</sub></td><td align="center" width="33%"><img src="docs/images/claude-chain.png" width="240" alt="Steps an agent took"><br><sub>Steps</sub></td><td align="center" width="33%"><img src="docs/images/claude-files.png" width="240" alt="Changed files"><br><sub>Files</sub></td></tr>
<tr><td align="center" width="33%"><img src="docs/images/claude-commits.png" width="240" alt="Commits"><br><sub>Commits</sub></td><td align="center" width="33%"><img src="docs/images/claude-actions.png" width="240" alt="Stop, steer, recap"><br><sub>Actions</sub></td><td align="center" width="33%"><img src="docs/images/claude-steer.png" width="240" alt="Messages to send"><br><sub>Messages</sub></td></tr>
<tr><td align="center" width="33%"><img src="docs/images/claude-ask.png" width="240" alt="A permission request"><br><sub>Approve</sub></td><td align="center" width="33%"><img src="docs/images/claude-question.png" width="240" alt="A question with choices"><br><sub>Answer</sub></td><td align="center" width="33%"><img src="docs/images/claude-limits.png" width="240" alt="Usage limits"><br><sub>Limits</sub></td></tr>
</table>

</details>

To connect it, run this once. It saves a copy of your settings before changing them.

```sh
~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py install claude
```

Do you use a different tool? Codex, Aider and others can send their news to Owly too. See
[Agents](docs/USER_GUIDE.md#agents).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your pet

Owly has 23 faces. Give it a shake and it gets dizzy. Leave it alone and it yawns, then looks around for you. Play some
music and it puts on headphones and nods along. Its side lights share the mood: quick when it plays, dim when it sleeps,
pink in love. Come back after a few days away and it tells you it missed you.

It gets hungry, so give it a snack now and then. As you use it, it earns hats, scarves and even a crown. And if a friend
has an Owly too, the two can spot each other and say hello.

<p align="center">
  <img src="docs/images/owl-faces.png" width="760" alt="Every face the owl makes">
</p>

<p align="center">
  <img src="docs/images/renders/pet.jpg" width="100%" alt="The owl and its things, another owl nearby, and the home screen with an agent waiting">
</p>
<p align="center"><sub>Feed it and dress it &nbsp;·&nbsp; Meet other owls &nbsp;·&nbsp; It lives on your Home screen</sub></p>

[Meet the owl](docs/OWL.md): every face and what brings it out.

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your phone

<p align="center">
  <img src="docs/images/renders/phone.jpg" width="100%" alt="Notifications, the home screen and the weather">
</p>
<p align="center"><sub>Notifications and calls &nbsp;·&nbsp; Your day at a glance &nbsp;·&nbsp; Weather where you are</sub></p>

Pair Owly with your phone over Bluetooth and use it to play, pause, skip and turn the volume up. The lights on its
sides dance to the song.

With an iPhone, your messages and calls show up on Owly too. Android phones can't do that yet, but we
[plan to add it](docs/ROADMAP.md).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Cards you can scan

<p align="center">
  <img src="docs/images/renders/cards.jpg" width="100%" alt="Card templates by occasion, a preview, and a finished card with its code">
</p>
<p align="center"><sub>Pick an occasion &nbsp;·&nbsp; Preview it &nbsp;·&nbsp; Hold it out</sub></p>

Met someone and have no card on you? Tap **Quick card**, type your name and number, and hold Owly out. They point their
phone's camera at it and you are in their contacts.

There are more than forty designs, for work, for events and for children. You can also make a code for a website, an
email address or a short note. [More about cards](docs/USER_GUIDE.md#cards).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your browser is the remote

Turn on Wi-Fi on Owly, scan the code on its screen and type the PIN. A page opens in your browser, and you have nothing
to install. From there you can write apps, edit your cards with a real keyboard, move files and update Owly.

<p align="center">
  <img src="docs/images/web-code.png" width="49%" alt="The Code tab: a Lua app with Live ticked, edited in the browser">
  <img src="docs/images/web-home.png" width="49%" alt="The Home tab: the owl, battery, connections and a Get started list">
</p>

The page is locked with a PIN, but what you send is not encrypted, so only use it on a network you trust.
[More about the web page](docs/USER_GUIDE.md#wi-fi-and-the-web-page).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Make it yours

Pick your colours, a wallpaper and a screensaver, and the light follows your theme. Dress the owl. Choose from ten languages.
Need a lamp? The torch turns the side lights any colour you like.
[See every screen](docs/SCREENS.md).

<p align="center">
  <img src="docs/images/renders/yours.jpg" width="100%" alt="Apps, every app at once and Play mode">
</p>
<p align="center"><sub>Your apps &nbsp;·&nbsp; All of them at once &nbsp;·&nbsp; Game pad or mouse</sub></p>

Here is a complete app. It draws a green ball that rolls about as you tilt Owly. On the web page, choose **Code**, then
**+ App**, paste it in and press **Run**.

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

Owly can do more than draw balls. It can show a message when your program finishes, press keys on your computer, or call
a web address when you tap a button. [Automation](docs/AUTOMATION.md) has examples to copy.

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Install

You need an **M5Stack Core2** (the AWS edition has the lights on the sides), a USB-C cable and, if you have one, a microSD
card formatted as FAT32.

**1. Put Owly on the board.** Open the [install page](https://vilaksh01.github.io/Owly-Bot/install/) in Chrome or Edge, plug
the Core2 in and press **Install**.

To build it yourself, install [PlatformIO](https://platformio.org/install/cli), then:

```sh
git clone https://github.com/vilaksh01/Owly-Bot && cd Owly-Bot/firmware
pio run -t upload          # about two minutes; the screen stays still while it installs
```

Or flash a ready-made image from the [releases page](https://github.com/vilaksh01/Owly-Bot/releases) (the
[user guide](docs/USER_GUIDE.md#install) shows how). Owly starts with a short setup.

**2. Connect your phone or computer.** Open its Bluetooth settings and choose your Owly. An iPhone asks whether Owly may show
its notifications; allow it.

**3. Add the bridge to your computer.** This small program lets Owly talk to your coding agent, press shortcut keys and
show song names. If you only use a phone, skip this step. Otherwise run this once:

```sh
curl -fsSL https://github.com/vilaksh01/Owly-Bot/releases/latest/download/install-owly.sh | sh   # Mac, Linux
```

On Windows, download `install-owly.cmd` from the releases page and run it. The installer checks its download and asks
before it changes anything of yours.

**4. Check that all is well.** Run `~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py doctor`. It tells you what works,
and how to fix what doesn't. On Windows, use the paths the installer printed.

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Works with

| | iPhone | Android | Mac | Windows | Linux |
|---|:---:|:---:|:---:|:---:|:---:|
| Music and volume | ✓ | ✓ | ✓ | ✓ | ✓ |
| Notifications and calls | ✓ | soon | | | |
| Coding agents and shortcuts | | | ✓ | ✓ | ✓ |
| Web page | ✓ | ✓ | ✓ | ✓ | ✓ |
| Game pad, mouse | ✓ | ✓ | ✓ | ✓ | ✓ |

We have tried Owly with an iPhone and a Mac. If you use something else, please
[tell us how it went](docs/TESTING.md).

Owly doesn't need an account. What it knows about you stays on your own devices. If you are curious about what is inside,
see [Hardware](docs/HARDWARE.md), [reliability](docs/RELIABILITY.md) and
[moving Owly to another board](docs/PORTING.md).

## Built with

The firmware is C++ on [Arduino-ESP32](https://github.com/espressif/arduino-esp32), which brings ESP-IDF and FreeRTOS, and it is
built with [PlatformIO](https://platformio.org). [LVGL](https://lvgl.io) draws the screens,
[M5Unified and M5GFX](https://github.com/m5stack/M5Unified) drive the board,
[NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) does Bluetooth and [Lua](https://www.lua.org) runs the small apps.
Every library and its licence is in [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES.md).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Build on it

Would you like Owly to switch on a lamp, or steer a little robot? A Lua app can do that over Wi-Fi or through your
computer. Parts wired straight to the board need a short driver in C++ for now.
[Accessories](docs/EXTENDING.md#accessories-and-peripherals) explains how.

Don't have the board yet? You can try Owly on your computer. The same program runs there and shows its screen in your
browser:

```sh
pio run -d firmware -t envdump         # once: fetches the libraries
python3 firmware/sim/build.py --run    # then open http://127.0.0.1:8765
```

Tried on macOS. [What it can and cannot do](docs/EXTENDING.md#the-emulator).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Join the flock

You don't have to be an expert. A ten-line game, a wallpaper, a translation, a case you printed, or a note saying that
something broke: each one helps.

- Never written a program? Try our [seven short lessons](docs/learn/README.md). Children can do them with a grown-up.
- Made something? [Show it off](docs/COMMUNITY.md), with your name on it.
- Want to change Owly itself? Start with [CONTRIBUTING.md](CONTRIBUTING.md). Everyone who helps is listed in
  [CONTRIBUTORS.md](CONTRIBUTORS.md).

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

Please follow the [code of conduct](CODE_OF_CONDUCT.md). Security problems go to [SECURITY.md](SECURITY.md).

## Credits

Owly was started by Sumit ([vilaksh01](https://github.com/vilaksh01)) and is made better by everyone who contributes. Put
`-- by: your name` at the top of an app and Owly shows it under the app ([how credit works](CONTRIBUTING.md#credit)). Sumit is
also on [Hackster](https://www.hackster.io/vilaksh01), [Devpost](https://devpost.com/vilaksh01),
[X](https://x.com/vilaksh01) and [LinkedIn](https://www.linkedin.com/in/sumit-kumar-343284199/).

## Licence

Owly is released under the [Apache-2.0 licence](LICENSE). It uses other people's work, listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The wallpapers are photographs from NASA. NASA is not connected with this
project.
