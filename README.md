<p align="center">
  <img src="docs/images/banner.svg" width="500" alt="Owly, a pocket companion for people who build">
</p>

<p align="center">
  <a href="LICENSE"><img alt="Apache-2.0" src="https://img.shields.io/badge/licence-Apache--2.0-2be35a"></a>
  <img alt="Built with PlatformIO" src="https://img.shields.io/badge/built%20with-PlatformIO-f5822a">
  <a href="CONTRIBUTING.md"><img alt="Pull requests welcome" src="https://img.shields.io/badge/pull%20requests-welcome-2be35a"></a>
</p>

<p align="center">
  <a href="#quick-start"><b>Quick start</b></a> ·
  <a href="docs/USER_GUIDE.md"><b>User guide</b></a> ·
  <a href="#build-on-it"><b>Build on it</b></a> ·
  <a href="docs/IDEAS.md"><b>Ideas</b></a> ·
  <a href="#join-in"><b>Join in</b></a>
</p>

Owly is a small computer that sits next to your keyboard. It shows you what your coding agents
are working on, shows notifications from your phone, and controls the music and shortcuts on your
computer. There is also an owl living on it, and it notices when you pick it up.

Owly runs on the M5Stack Core2 today. We would like it to run on [other boards](docs/PORTING.md)
too, and you are welcome to help with that.

| | | | |
|:---:|:---:|:---:|:---:|
| ![Home](docs/images/home.png) | ![Home with agents working](docs/images/home-busy.png) | ![Agents](docs/images/agents.png) | ![Inbox](docs/images/inbox.png) |
| ![Apps](docs/images/apps.png) | ![Music](docs/images/music.png) | ![Calculator](docs/images/calc.png) | ![Clock](docs/images/clock.png) |
| ![First-time setup](docs/images/setup.png) | ![The owl](docs/images/pet.png) | ![Another owl nearby](docs/images/meet.png) | ![Settings](docs/images/settings.png) |

## Contents

- [What it does](#what-it-does)
- [Meet the owl](#meet-the-owl)
- [Quick start](#quick-start)
- [What works with what](#what-works-with-what)
- [Build on it](#build-on-it)
- [Join in](#join-in)
- [Licence](#licence)

## What it does

- **Coding agents.** You can see what Claude Code is doing, approve or stop it, and send it a
  short message without changing windows. Codex and other command line tools can report to it as
  well.
- **Phone.** Notifications and calls appear on Owly, so you can leave your phone alone while you
  work. [Not every phone can do this yet](#what-works-with-what).
- **Computer.** Control music and volume, and set up buttons for your own shortcuts.
- **Everyday tools.** Alarms, timers, a to-do list, voice notes, a calculator, an expense log, and
  notes that stay in step with Obsidian or any other folder.
- **Programming.** Write a small program in your browser or your own editor and see it run on the
  screen straight away. It is a good way for children to begin.
- **Privacy.** You do not need an account, and we do not run any servers. All the code is in this
  repository.

## Meet the owl

<p align="center"><img src="docs/images/owl.png" width="640" alt="The owl's moods"></p>

If you wake the owl, it wants to play. If you keep waking it, or wake it at night, it gets
grumpy. Shake it and it gets dizzy. It sleeps while you are away, and it starts looking for you
around the time you usually come back. You can feed it, dress it up, and let it meet other owls
nearby. The user guide has [the full list](docs/USER_GUIDE.md#the-owl).

## Quick start

You need an **M5Stack Core2** and a USB-C cable. The AWS edition also has lights on the sides. A
microSD card (FAT32) is optional.

Download this repository, install [PlatformIO](https://platformio.org/install/cli), connect the
Core2 and run:

```sh
cd firmware
pio run -t upload
```

Owly starts with a short setup. To connect your phone or computer, open its Bluetooth settings and
choose your Owly. If your phone asks whether Owly may show your notifications, allow it.

For coding agents and shortcuts, install the small bridge program on your computer. Either connect
Owly to Wi-Fi, open its web page and choose **Use with this computer**, or on a Mac or Linux run:

    curl -fsSL https://github.com/vilaksh01/Owly-Bot/releases/latest/download/install-owly.sh | sh

On Windows, run `install-owly.cmd` from the [releases page](https://github.com/vilaksh01/Owly-Bot/releases).

If you would rather not build it yourself, the [user guide](docs/USER_GUIDE.md#install) explains
how to install a ready-made release.

## What works with what

| | iPhone | Android | Mac | Windows | Linux |
|---|:---:|:---:|:---:|:---:|:---:|
| Music buttons | ✓ | ✓ | ✓ | ✓ | ✓ |
| Notifications and calls | ✓ | | | | |
| Agents and shortcuts | | | ✓ | ✓ | ✓ |
| Web control page | ✓ | ✓ | ✓ | ✓ | ✓ |

Owly pairs with any phone or computer that has Bluetooth. Notifications and calls currently work
only with iPhones, because Apple lets accessories read them and other systems need an extra app
that we have not built yet.

So far we have only tested with an iPhone and a Mac. If you try Android, Windows or Linux, please
[tell us how it went](.github/ISSUE_TEMPLATE/bug.md).

## Build on it

Here is a complete app. Open Owly's web page, press **+ App**, paste this in and press **Run**:

```lua
while true do
  local x, y = owly.tilt()
  owly.cls(0x000000)
  owly.disc(160 - x * 120, 105 + y * 80, 16, 0x2BE35A)
  owly.text(160, 190, "Tilt me", 0xFFFFFF, 2, true)
  owly.flip()
end
```

This is how the parts connect:

```mermaid
flowchart LR
  phone[Your phone] <-- Bluetooth --> owly((Owly))
  computer[Computer with the bridge] <-- Bluetooth --> owly
  browser[Any browser] <-- Wi-Fi --> owly
  agents[Claude Code, Codex, your tools] --> computer
```

| I want to | Read |
|---|---|
| Learn to code, step by step | [Seven sketches](docs/learn/README.md) |
| Find a project to try | [Ideas](docs/IDEAS.md) |
| Write a script, an app or a driver | [Extending](docs/EXTENDING.md) |
| Find my way around the code | [Architecture](docs/ARCHITECTURE.md) |
| Put Owly on another board | [Porting](docs/PORTING.md) |
| Talk to Owly from my own program | [Protocol](docs/PROTOCOL.md) |
| Work on it with a coding agent | [AGENTS.md](AGENTS.md) |

## Join in

Everyone is welcome, whether you are a student, a maker, a professional or you simply like owls.
You do not need to know embedded programming. A small Lua app, a clearer sentence in these pages
or a report that something broke on your laptop all help.

- Try Owly on Windows, Linux or Android and tell us what happened.
- Share a [program you wrote](docs/COMMUNITY.md), a wallpaper idea or a new mood for the owl.
- Bring Owly to another board you own.
- If you make hardware and would like Owly to run on it, please open an issue.

[CONTRIBUTING.md](CONTRIBUTING.md) explains how to get started, and we ask everyone to follow the
[code of conduct](CODE_OF_CONDUCT.md). If you find a security problem, please
[report it privately](SECURITY.md).

## Licence

Owly is released under the [Apache-2.0 licence](LICENSE). It uses other people's work, which is
listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The wallpapers are photographs from
NASA. NASA is not connected with this project.
