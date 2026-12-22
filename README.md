<p align="center">
  <img src="docs/images/brand/hero.svg" width="100%" alt="Owly: the little owl for your desk and pocket">
</p>

<h3 align="center">A desk pet with an owl's face.<br>It keeps an eye on your coding agents, your phone and your music,<br>and it has moods of its own.</h3>

<p align="center">
  <a href="#install"><img alt="Get started" src="https://img.shields.io/badge/Get%20started-F0342B?style=for-the-badge"></a>
  <a href="#join-the-flock"><img alt="Join in" src="https://img.shields.io/badge/Join%20in-8B5CF6?style=for-the-badge"></a>
  <a href="LICENSE"><img alt="Apache-2.0 licence" src="https://img.shields.io/badge/licence-Apache--2.0-4CC38A?style=for-the-badge"></a>
  <a href="docs/HARDWARE.md"><img alt="M5Stack Core2" src="https://img.shields.io/badge/M5Stack-Core2-1E8BFF?style=for-the-badge"></a>
</p>

<p align="center">
  <a href="#your-coding-agents"><b>Agents</b></a> &nbsp;·&nbsp;
  <a href="#your-pet"><b>Pet</b></a> &nbsp;·&nbsp;
  <a href="#your-phone"><b>Phone</b></a> &nbsp;·&nbsp;
  <a href="#cards-you-can-scan"><b>Cards</b></a> &nbsp;·&nbsp;
  <a href="#your-browser-is-the-remote"><b>Web</b></a> &nbsp;·&nbsp;
  <a href="#make-it-yours"><b>Make it yours</b></a> &nbsp;·&nbsp;
  <a href="docs/USER_GUIDE.md"><b>User guide</b></a> &nbsp;·&nbsp;
  <a href="docs/ROADMAP.md"><b>Roadmap</b></a>
</p>

<p align="center">
  <img src="docs/images/brand/screens.svg" width="100%" alt="Real Owly screens: approving a coding agent, the pet, and the home screen">
</p>

<table>
<tr>
<td width="33%" valign="top"><h3>Work</h3>See what your coding agents are doing. Approve, steer or stop them without leaving your chair.</td>
<td width="33%" valign="top"><h3>Play</h3>An owl that winks, sulks, sleeps and dances. Feed it, dress it, level it up and meet other owls.</td>
<td width="33%" valign="top"><h3>Make</h3>Write an app in a few lines of Lua and watch it run a moment later. Open source, down to the last pixel.</td>
</tr>
</table>

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your coding agents

<p align="center">
  <img src="docs/images/demo.gif" width="560" alt="A tour of the Agents screens: sessions, steps, changed files, steering, approval, question, limits and shortcuts">
</p>

Every Claude Code session is on one screen: working, waiting for you, finished or stopped. A permission request arrives with
what it wants to do, and you answer it with a tap.

| You can | How |
|---|---|
| **Approve** | Approve, deny, or leave it to the computer. A request too long to read in full cannot be approved from the device |
| **Answer** | Multiple-choice questions come up as buttons |
| **Steer** | Send a ready-made message or type your own, ask for a recap, or stop the run |
| **Follow** | The steps it took, the files it changed, the last commits |
| **Budget** | Five-hour and weekly use for each account |
| **Shortcuts** | Keys that change with the app in front. Your own go in `~/.owly/actions.json` |

<details>
<summary><b>See all the agent screens</b></summary>
<br>

<table>
<tr><td align="center" width="33%"><img src="docs/images/claude-now.png" width="240" alt="The session list"><br><sub>Sessions</sub></td><td align="center" width="33%"><img src="docs/images/claude-chain.png" width="240" alt="Steps an agent took"><br><sub>Steps</sub></td><td align="center" width="33%"><img src="docs/images/claude-files.png" width="240" alt="Changed files"><br><sub>Files</sub></td></tr>
<tr><td align="center" width="33%"><img src="docs/images/claude-commits.png" width="240" alt="Commits"><br><sub>Commits</sub></td><td align="center" width="33%"><img src="docs/images/claude-actions.png" width="240" alt="Stop, steer, recap"><br><sub>Actions</sub></td><td align="center" width="33%"><img src="docs/images/claude-steer.png" width="240" alt="Messages to send"><br><sub>Messages</sub></td></tr>
<tr><td align="center" width="33%"><img src="docs/images/claude-ask.png" width="240" alt="A permission request"><br><sub>Approve</sub></td><td align="center" width="33%"><img src="docs/images/claude-question.png" width="240" alt="A question with choices"><br><sub>Answer</sub></td><td align="center" width="33%"><img src="docs/images/claude-limits.png" width="240" alt="Usage limits"><br><sub>Limits</sub></td></tr>
</table>

</details>

Add the hooks once. The command keeps a backup of your settings:

```sh
~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py install claude
```

Codex, Aider and any other command-line tool can report too, with `owly.py send` and `owly.py wrap`.

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your pet

Owly has 23 moods. It is surprised when an agent waits for you, dizzy when you shake it, loved up when a job finishes,
asleep at bedtime, and it misses you when you have been away. It learns the hours you usually keep.

<p align="center">
  <img src="docs/images/owl-faces.png" width="760" alt="Every face the owl makes, from a real device">
</p>

<table>
<tr><td align="center" width="33%"><img src="docs/images/pet.png" width="240" alt="The owl and its things"><br><sub>Feed it and dress it</sub></td><td align="center" width="33%"><img src="docs/images/meet.png" width="240" alt="Another owl is nearby"><br><sub>Meet other owls</sub></td><td align="center" width="33%"><img src="docs/images/home-busy.png" width="240" alt="Home with agents working"><br><sub>It lives on your Home screen</sub></td></tr>
</table>

[Meet the owl](docs/OWL.md): every face and what brings it out.

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your phone

<table>
<tr><td align="center" width="33%"><img src="docs/images/inbox.png" width="240" alt="Notifications"><br><sub>Notifications and calls</sub></td><td align="center" width="33%"><img src="docs/images/home.png" width="240" alt="Home screen"><br><sub>Your day at a glance</sub></td><td align="center" width="33%"><img src="docs/images/weather.png" width="240" alt="Weather"><br><sub>Weather where you are</sub></td></tr>
</table>

Music and volume work from Android phones and iPhones over plain Bluetooth, and the side lights follow the song.
Notifications and calls arrive on Owly from an iPhone today. Android notifications are [on the roadmap](docs/ROADMAP.md).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Cards you can scan

<table>
<tr><td align="center" width="33%"><img src="docs/images/cards-new.png" width="240" alt="Templates by occasion"><br><sub>Pick an occasion</sub></td><td align="center" width="33%"><img src="docs/images/cards-preview.png" width="240" alt="Preview a template"><br><sub>Preview it</sub></td><td align="center" width="33%"><img src="docs/images/card.png" width="240" alt="A finished card"><br><sub>Hold it out</sub></td></tr>
</table>

**Quick card** makes your business card in seconds. There are over forty templates for work, events, personal and kids, in
nine hues, light or dark. The same screen makes a website, an email, a note, your token use, your owl and your top tracks.
[More about cards](docs/USER_GUIDE.md#cards).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Your browser is the remote

Turn on Wi-Fi on Owly, scan the code and type the PIN. There is nothing to install: the page is served by Owly itself,
wears its colour and shows its mood.

<p align="center">
  <img src="docs/images/web-code.png" width="49%" alt="The Code tab: a Lua app with Live ticked, edited in the browser">
  <img src="docs/images/web-home.png" width="49%" alt="The Home tab: the owl, battery, connections and a Get started list">
</p>

| Feature | What it does |
|---|---|
| **Live reload** | Tick **Live** and the app restarts on Owly moments after you stop typing. A mistake shows its line, and the last good version keeps running |
| **Your own editor** | `owly.py watch ball.lua` runs the file every time you save, over Bluetooth, or over Wi-Fi with `--host` |
| **Files and cards** | Manage the memory card, take a screenshot, edit your cards with a real keyboard |
| **Updates** | Upload new firmware from the page, then confirm on Owly |
| **Remote control** | From Owly: music, volume and a deck of shortcut keys. From the computer: send messages with `owly.py notify` or the web API |

The page is protected by a PIN but is not encrypted, so use it on networks you trust.
[More about the web page](docs/USER_GUIDE.md#wi-fi-and-the-web-page).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Make it yours

Eleven themes, wallpapers, screensavers, ten languages, clothes for the owl, folders of apps. [See every screen](docs/SCREENS.md).

<table>
<tr><td align="center" width="33%"><img src="docs/images/apps.png" width="240" alt="Apps"><br><sub>Your apps</sub></td><td align="center" width="33%"><img src="docs/images/settings.png" width="240" alt="Settings"><br><sub>Your settings</sub></td><td align="center" width="33%"><img src="docs/images/play.png" width="240" alt="Play mode"><br><sub>Game pad, keyboard or mouse</sub></td></tr>
</table>

Here is a whole app. On the web page, choose **Code**, **+ App**, paste it in and press **Run**:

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

| To | Use |
|---|---|
| Tell Owly | `owly.py notify` from a script, cron or CI. The web API, with a PIN, for Home Assistant, Shortcuts or `curl`. JSON lines over Bluetooth or USB |
| Do something | Tiles that press keys, open apps or run your own commands, and differ between an editor and a terminal |
| Lua apps | Draw, touch, tilt, sound, lights, files, the web and your computer. A button that calls a webhook is ten lines |
| Agents | Hooks for Claude Code, and `send` and `wrap` for anything else |

[Automation](docs/AUTOMATION.md) has recipes, and the [protocol](docs/PROTOCOL.md) lists the exact messages.

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Install

You need an **M5Stack Core2** (the AWS edition also has side lights), a USB-C cable and, if you like, a microSD card (FAT32).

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

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Works with

| | iPhone | Android | Mac | Windows | Linux |
|---|:---:|:---:|:---:|:---:|:---:|
| Music and volume | ✓ | ✓ | ✓ | ✓ | ✓ |
| Notifications and calls | ✓ | soon | | | |
| Coding agents and shortcuts | | | ✓ | ✓ | ✓ |
| Web page | ✓ | ✓ | ✓ | ✓ | ✓ |
| Game pad, keyboard, mouse | ✓ | ✓ | ✓ | ✓ | ✓ |

So far Owly has been tried on an iPhone and a Mac. Using another? [Tell us how it went](docs/TESTING.md).

Under the hood: an ESP32 with a 320 x 240 touch screen, battery, motion sensor, microphone and speaker. No account, and
nothing leaves your devices except what you ask for. [Hardware](docs/HARDWARE.md), [reliability](docs/RELIABILITY.md),
[porting to your own board](docs/PORTING.md).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Build on it

Owly is a small platform as much as a gadget. Write apps in Lua, and let them drive your own lamp, robot or legs over
Wi-Fi or through your computer. A wired accessory takes a short C++ driver today. Driving pins from Lua is
[next on the roadmap](docs/ROADMAP.md). [Accessories and peripherals](docs/EXTENDING.md#accessories-and-peripherals).

No Core2 yet? The emulator runs Owly's own firmware on your computer and shows its screen in the browser:

```sh
pio pkg install -d firmware            # once: fetches the libraries
python3 firmware/sim/build.py --run    # then open http://127.0.0.1:8765
```

Tried on macOS. [What it can and cannot do](docs/EXTENDING.md#the-emulator).

<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>

## Join the flock

Owly is made to be shared. A ten-line app, a new mood, a wallpaper, a translation, a case you printed or a report that
something broke all count.

- Write your first program with [seven short sketches](docs/learn/README.md), made for beginners and children with a grown-up.
- Share what you made on the [community page](docs/COMMUNITY.md), with your name on it.
- Bring Owly to a [board you own](docs/PORTING.md).
- Start with [CONTRIBUTING.md](CONTRIBUTING.md). Everyone who helps goes in [CONTRIBUTORS.md](CONTRIBUTORS.md).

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
