# Owly user guide

This guide covers everything Owly can do, roughly in the order you will need it. If you are new,
read the [README](../README.md) first.

- [The owl](#the-owl)
- [What works where](#what-works-where)
- [Install](#install)
- [First five minutes](#first-five-minutes)
- [Pair](#pair)
- [Using it](#using-it)
- [The bridge (Mac, Windows, Linux)](#the-bridge-mac-windows-linux)
- [Calls and clearing](#calls-and-clearing)
- [The deck](#the-deck)
- [Agents](#agents)
- [Wi-Fi and the web page](#wi-fi-and-the-web-page)
- [Updates](#updates)
- [To-do, reminders and notes](#to-do-reminders-and-notes)
- [Scripts and apps](#scripts-and-apps)
- [Privacy](#privacy)

## The owl

The owl is a small pet that lives on the device. You will see it on the home screen and in the
Night owl screensaver, and it reacts to what is going on around it.

![The owl's moods](images/owl.png)

| When | The owl |
|---|---|
| You pick it up while it is asleep | wants to play, but gets grumpy if you keep waking it or it is night |
| You shake it | gets dizzy, and cross if you shake it again |
| It lies face down, or it is late | goes to sleep |
| Nobody touches it | yawns, then looks for you if this is a time you are usually there |
| An agent needs you, finishes or is working | looks surprised, pleased or busy |
| The battery is low, it is warm, or messages pile up | looks sad, pants or gives you a look |

The owl hoots when you play with it and when you first switch it on, and now and then when you pick
it up. It is quieter at night. With Do Not Disturb on, it stays silent. You can turn its sounds off
in **Settings > Sound and haptics > Owl sounds**. Owly learns which hours you usually use it, and
this stays on the device. If you prefer a clock on the home screen, change it in
**Settings > Home screen**.

The screensaver runs while Owly is charging. You can also let it run on battery.

## Setting up

The first time you switch on a new Owly, it asks for your name and a name for the owl, helps you
connect your phone or computer, and offers to join Wi-Fi. You can skip any step, and the left
circle takes you back. To go through it again, choose **Settings > Set up again**.

## Meeting other Owlys

This is off unless you turn it on, either during setup or in Settings. When another Owly comes
close, you see its owl's eyes and the words **New owl spotted**, and you can wave back. The
**Find owls** button on the owl's screen lists the owls around you and roughly how far away they
are. The distance is estimated from the Bluetooth signal, so it is not exact.

While this is on, Owly sends out your owl's name, colour and outfit. It does not send your name.
Anyone close by with a Bluetooth scanner can read what is sent. It uses some battery, and it stops
in battery saver mode.

## Looking after your owl

The owl's screen has three buttons:

- **Snack** feeds it. It gets hungry over the course of a day and lets you know.
- **Dress** changes what it is wearing. Other owls see it dressed the same way.
- **Find owls** looks for other Owlys nearby.

Your owl starts with a cap. You unlock more things by using Owly and by meeting people. Its level
goes up as your agents finish work and as you pet it.

| Item | How to unlock it |
|---|---|
| Bow tie, glasses, scarf, headphones | Reach level 2, 3, 4 and 6 |
| Flower, party hat, crown | Meet 1, 3 and 10 different owls |

## Using more than one Owly

Every Owly has its own four character code, shown in **Settings > About**. It keeps two devices in
the same room apart. For a unit with the code 3A7F:

| | Name |
|---|---|
| Bluetooth | `Owly 3A7F` |
| Its own Wi-Fi hotspot | `Owly-3A7F` |
| Web page on your network | `owly-3a7f.local` |

If you do not name your owl, it picks a name of its own, such as Molly-owl or Growly-owl.

One Owly can be connected to a phone and several computers at the same time. On the computer side,
the bridge works with one Owly. If it finds two nearby, it asks which one is yours
(`owly.py device 3A7F`) and remembers your answer.

## What works where

| | iPhone | Android | Mac | Windows | Linux |
|---|---|---|---|---|---|
| Play, skip, volume | yes | yes | yes | yes | yes |
| Phone or computer notifications | yes | no | no | no | no |
| Clock sets itself | yes | web page or Wi-Fi | bridge or Wi-Fi | bridge or Wi-Fi | bridge or Wi-Fi |
| Shows what is playing | yes | no | bridge | bridge (`winsdk`) | bridge (`playerctl`) |
| Shortcut deck and actions | no | no | bridge | bridge | bridge |
| Web control page over Wi-Fi | yes | yes | yes | yes | yes |
| Owly's battery level shown by the phone or computer | not checked | not tried | not tried | not tried | not tried |

So far we have tested with an iPhone, a Mac, and the web page opened on a Mac. **We have not tried
Android, Windows or Linux yet.** The shortcut code for Windows and Linux has only been tested
without those systems. An iPad, or a computer without the bridge, can use the media buttons.

Owly can show text in English and other Latin-based languages, Cyrillic, Vietnamese, Arabic,
Persian, Hebrew and common Chinese characters. It cannot yet show Hindi or other Indian scripts,
Thai, Japanese kana, Korean or emoji. The menus are in English only.

## Install

**Without building it.** Download `owly-core2-full.bin` from the project's releases page, connect
the Core2 with USB and run:

    python -m pip install esptool
    python -m esptool --chip esp32 write_flash 0x0 owly-core2-full.bin

This deletes all saved settings and pairings, so only use it for a new device or to repair one. If
your Owly is already working, update it from its web page or the memory card instead. We have not
yet tried this on a brand new unit.

**From source.**

    cd firmware
    pio run -t upload

## First five minutes

1. **Memory card (optional).** With a FAT32 microSD card you also get voice notes, typed notes,
   files, scripts and your message history. Insert it before switching on. Alarms, timers, the
   to-do list, media controls and notifications work without a card. Owly never formats it.
   Use a card from a known brand (Class 10 or better). Cheap or worn cards can stall for
   seconds, and then big file transfers fail.
2. **Connect** your phone or computer as described below, or join Wi-Fi.
3. **Time.** An iPhone or the bridge sets the clock for you. If you only use Wi-Fi, choose your time
   zone in **Settings > Date and time**, and change it there when daylight saving starts or ends.
   Without any connection, turn **Set automatically** off and enter the date and time.

## Pair

Open Bluetooth settings on your phone or computer and choose your Owly, for example **Owly 3A7F**.
If Owly shows a six digit code, type it in.

| On | Steps |
|---|---|
| iPhone | Settings > Bluetooth > your Owly. Then tap (i) beside it and turn on **Share System Notifications**. |
| Android | Settings > Connected devices > Pair new device. |
| macOS | System Settings > Bluetooth > Connect. |
| Windows 11 | Settings > Bluetooth & devices > Add device. |
| Ubuntu | Settings > Bluetooth, or `bluetoothctl`: `scan le`, `pair`, `trust`, `connect`. |

Owly can be connected to four devices at once.

**If a device will not reconnect:** if you pressed Disconnect for it on Owly, tap **Reconnect** or
**Pair new** under Devices, or restart Owly. If you removed Owly on your phone with "Forget This
Device", choose it again in the phone's Bluetooth settings and type the code. If it does not appear
in the list, turn the phone's Bluetooth off and on again.

## Using it

| | Left circle | Middle circle | Right circle |
|---|---|---|---|
| Home | Inbox | Apps | Do Not Disturb |
| In an app | Back | Home | The app's main action |
| Press and hold | Devices | Voice note | Screen off |

- Pull down from the top right: control panel. From the top left: notifications.
- Swipe sideways to go back or turn pages.
- Side button: press to turn the screen off or on. After turning it off this way, touching the
  screen does not wake it. Hold for one second for slide-to-power-off and Restart. Holding it for
  four seconds forces the device off.
- Press and hold one of the three icons on Home to change it.

## The bridge (Mac, Windows, Linux)

The bridge is a small program that runs on your computer. There are two easy ways to install it.
The installer asks before it connects to your coding agents or starts when you log in.

- **From Owly.** Turn on Wi-Fi on Owly, open its web page on that computer and choose **Use with
  this computer**. This installer already knows which Owly is yours.
- **From the release.** No Owly needed yet. On a Mac or Linux, paste this in a terminal:

      curl -fsSL https://github.com/vilaksh01/Owly-Bot/releases/latest/download/install-owly.sh | sh

  On Windows, download `install-owly.cmd` from the same releases page and run it. Both check what
  they download against the checksum published with the release, which catches a broken or
  changed download. To read the script first, download it and open it in an editor.

You can also install it yourself from a copy of this repository:

    cd bridge
    python3 -m venv .venv
    .venv/bin/pip install -r requirements.txt        # Windows: .venv\Scripts\pip
    .venv/bin/python owly.py run                     # leave running
    .venv/bin/python owly.py autostart               # optional: start at every login

The bridge works with the Owly the installer came from, or the only one nearby. If there are
several, run `owly.py device` to list them and `owly.py device 3A7F` to choose one.

Extra setup for each system:

| System | For the shortcut deck | For "now playing" |
|---|---|---|
| Mac | System Settings > Privacy & Security > Accessibility: allow the app that runs the bridge | `brew install media-control`. Without it: Spotify, Music, and YouTube tabs |
| Windows | nothing | `pip install winsdk` |
| Linux, X11 | `xdotool` | `playerctl` |
| Linux, Wayland (Ubuntu default) | `ydotool`, with `ydotoold` running | `playerctl` |

## Calls and clearing

When your phone rings, including calls from apps such as WhatsApp, Owly shows **Decline** and
**Accept** buttons, or **End call** during a call. The sound stays on the phone. Accessories like
this one are not allowed to mute a call, switch to the speaker or reply to messages. Calls and
notifications currently work with iPhones only.

In the inbox, swipe a message sideways to remove it.

## The deck

The deck is a set of shortcut buttons, found under Agents > Deck, or **Shortcuts** on the Playing
screen. It has five pages of six buttons. The first page is for AI chats and coding agents (Accept,
Stop, Mode, Continue, Paste and send, New chat). The others have everyday shortcuts, VS Code,
meetings, and apps such as Teams, Outlook, Calculator, your browser and your files.

A shortcut goes to whichever app is in front on your computer, so check before you tap. We have not
tried opening apps on Windows or Linux yet.

A computer without the bridge still has Mail, Calc, Files, Search and Web buttons on the Playing
screen. Which of these work depends on the computer, and Teams cannot be opened this way.

Change the tiles in `~/.owly/actions.json` (made on first run). Each entry has a `label`, an
`icon` and one of `open` (an app name, path or address), `keys` (`"mod+shift+o"`, where `mod` is
Cmd or Ctrl), `type` (text, then Return) or `run` (a command; its output comes back to the device).

## Agents

| Agent | How |
|---|---|
| Claude Code (terminal or VS Code) | `owly.py install claude` |
| Codex CLI | `owly.py install codex`, then run `/hooks` in Codex and trust them |
| Any command-line agent | `owly.py wrap --agent aider -- aider` |
| Scripts and CI | `owly.py send --agent ci --state done --msg "build passed"` or `owly.py notify --title Build --body passed` |
| ChatGPT and Claude apps | Their phone notifications arrive with your other messages; the deck drives them on a computer |

Once set up, **Agents** lists your Claude Code sessions. Tap one to see its project, how long it
has been running and its progress, with four tabs underneath.

- **Live** shows what it is doing, newest first: your request, its replies, the files it read or
  changed and the commands it ran. Tap a line to read all of it.
- **Files** shows what has changed since the last commit, and **Commits** shows the recent history.
- **Actions** has Stop (tap twice), Steer, Recap, Copy reply, Open project and Notify me.

Restart any sessions that were already open.

- **Stop** ends its turn at the next step.
- **Steer** sends it a message, either a ready-made one or your own. It arrives after the current
  step, or just before it finishes.
- A finished session is not listening any more. Use **Shortcuts > Continue** with its window in
  front.

These features use Claude Code's documented hooks. The test `test/agents_e2e.py` presses every
agent button and checks what reaches the hooks, using a pretend session. With a real session we
have seen the live view and Steer work. The other buttons have only been tested with the pretend
one. The model and context numbers come from Claude Code's terminal status line.

**Several accounts.** The bridge finds each signed-in account in `~/.claude`, `~/.claude-*` and
`CLAUDE_CONFIG_DIR` (add other folders with `OWLY_CLAUDE_DIRS`). **Agents > Usage** has a card for
each, with the ones working now on top. Only the account's email name is read, never its sign-in
tokens. `install claude` sets up all of them.

**Usage limits.** Claude Code shows these in its terminal status line if you have a Claude
subscription. To see them when nothing is running, or if you use the VS Code panel, install the
CodexBar command line tool
([macOS](https://github.com/steipete/CodexBar), [Windows](https://github.com/nesszer/Win-CodexBar));
the bridge reads it every two minutes if it finds it. This has only been tested with a stand-in.

`install` makes a copy of the settings file before changing it, and `--uninstall` removes the hooks. To set up
one folder only, add `--config-dir <folder>`.

Owly cannot list or approve Claude sessions that run in the cloud, because there is no public way
to do that.

## Wi-Fi and the web page

Open **Wi-Fi** on the device, choose one of the two, then scan the QR code.

| | Join your network | Owly's own hotspot |
|---|---|---|
| Use it when | you have Wi-Fi at home or at work | there is none, or a guest network keeps devices apart |
| Your computer | stays online | leaves its own network and has no internet |
| Open | the address or the name on the Wi-Fi screen | the address on the Wi-Fi screen |

Joining your network is the better choice. The name looks like `owly-3a7f.local`, with your Owly's
own four characters. Some phones and computers, Android especially, cannot look such names up: type
the number address instead. Wi-Fi stays off until you turn it on, including after a restart.

From the web page you can send messages, change settings, manage files, edit and run scripts and
manage saved networks. You can update a password or forget a network there or on the device.

The page is protected by a six digit PIN that changes every time, but it is not encrypted, so only
use it on networks you trust. On battery, Wi-Fi turns off after 15 minutes without use.

## Updates

You can update in three ways. Owly always asks you to confirm on the device first.

| From | How |
|---|---|
| Web page | Wi-Fi > open the page > **Update Owly** > choose `firmware.bin` |
| SD card | Put it at `/owly/update.bin`; Settings shows **Update on the card** |
| USB | `pio run -t upload` |

An update only replaces the program. Your settings, pairings, Wi-Fi networks and memory card stay as
they are, and your Lua programs do not need updating.

If a new version fails within 20 seconds of starting, Owly should return to the old one. We have
tested updating from the web page, which takes about two minutes. We have not yet tested updating
from the card or returning to the old version.

## To-do, reminders and notes

**Expenses** is a quick log for what you spend: tap **Add expense**, type the amount, pick a
category. It shows today and this month, and the **Currency** row changes the symbol. With a card,
every entry is also written to `expenses.csv`, which opens in any spreadsheet. It needs the clock
to be set.

**To-do** holds up to 30 tasks. Open a task to set a reminder. It rings whatever you are doing,
with **Done** and **In 10 minutes** buttons. **Notes** are short Markdown files stored on the card,
which you can read on Owly and edit one line at a time.

To see them on your other devices, choose a folder on a computer running the bridge:

    owly.py notes ~/Documents/MyVault/Owly     # a folder inside an Obsidian vault, iCloud Drive, Dropbox...
    owly.py notes --off

Your tasks are saved in `To-do.md` as check boxes, with reminders written like
`(@2026-12-21 09:00)`. Your notes are the other `.md` files. You can edit on either side and the
changes are combined. If a note was changed in both places, you get both copies. A note you delete
on Owly moves to a `.trash` folder, and notes over 4 KB stay on the computer only. To get them on
your phone, use the folder's own syncing, such as Obsidian Sync, iCloud or Syncthing. Owly cannot
write to Apple Notes, Reminders or Google Keep.

## Scripts and apps

Owly runs programs written in Lua. You can edit them on the web page under **Scripts**. With
**Live** ticked, an app restarts on Owly shortly after you stop typing. On Owly itself, **Scripts**
lets you create, edit, run, rename and delete them, and it marks the line with a mistake.

**Using your own editor.** With the bridge running, this command runs the file on Owly, and runs
it again each time you save. It works over Bluetooth, so you do not need Wi-Fi or a PIN.

    python3 bridge/owly.py watch ball.lua

If there is a mistake, you see the line number, and the last working version keeps running.

Scripts are kept in `/owly/scripts` on the card and run from **Scripts**. Full screen apps are kept
in `/owly/apps` and appear with the other apps. A program cannot load other code or reach Owly's own
memory, and you can always leave one with Back. Owly puts three examples on the card: `bounce.lua`,
`sketch.lua` and `dice.lua`.

**Over Wi-Fi.** You can also send the file without the bridge, using the address and PIN that Owly
shows on its Wi-Fi screen:

    python3 bridge/owly.py watch ball.lua --host owly-3a7f.local

**Without an Owly.** `python3 tools/simulate.py ball.lua` runs the program in your browser. The
mouse is your finger and the arrow keys tilt it. Try it on a real Owly too before you share it.

**Adding someone else's app.** `owly.py add` takes a file or an `https` address. It shows you the
program first and only sends it if you agree. An app can do anything Owly can do, so read it before
you say yes.

    python3 bridge/owly.py add https://example.com/rain.lua

**Programs that start by themselves.** One script can run every time you switch Owly on. Choose it
in **Scripts > More > At start**, or tick **Run at start** on the web page. It steps aside when you
run something else and comes back afterwards. Owly skips it if it has just restarted after a crash.

**Stopping and removing.** **Settings > Apps** shows what is running, with a **Stop** button, and
everything installed, with **Remove**.

**An app's icon.** Either put a square PNG beside it with the same name (`dice.png` for
`dice.lua`, up to 256 px and 64 KB), or name a built-in icon in comments at the top of the script:

    -- icon: dice
    -- colour: #32D74B      (optional)

Icons: `dice ball pencil heart star game music mic folder owl gear sun moon bell torch timer calc
code wifi mail spark speaker bluetooth`.

    owly.show(title, text)     owly.note(title, text)     owly.wait(ms)
    owly.tone(hz, ms)          owly.buzz(ms)              owly.light(0xRRGGBB, ms)
    owly.media("play")         -- next, prev, mute, quieter, louder
    owly.clipboard(text)       owly.action("lock")        -- both need the bridge
    owly.battery()             owly.time()                owly.millis()
    owly.tilt()                -- x, y, z
    owly.read(name)            owly.write(name, text)     -- kept in /owly/data
    owly.online()              owly.get(url)              owly.post(url, body)

An app draws on a 320 x 210 canvas:

    owly.cls(colour)
    owly.fill(x, y, w, h, colour, round)  owly.box(x, y, w, h, colour, round)
    owly.disc(x, y, r, colour)            owly.circle(x, y, r, colour)
    owly.tri(x1, y1, x2, y2, x3, y3, colour)
    owly.line(x1, y1, x2, y2, colour, width)
    owly.text(x, y, text, colour, size, centred)
    owly.flip()                           -- show what was drawn
    owly.touch()      owly.tapped()       owly.button()      -- finger and right circle
    owly.awake()                          -- keep the screen on

Scripts do not check HTTPS certificates, so do not send passwords or other secrets from them.

## Starting again

**Settings > About > Factory reset** takes Owly back to how it was out of the box. It erases your
settings, pairings, Wi-Fi networks, lists, message history and your owl, then starts the setup
again. Files you made on the memory card, such as notes, recordings and scripts, are kept unless you
turn on **Also erase my files**. Turn it on before you give an Owly away.

Your phone and computers still remember the old pairing. Remove Owly from their Bluetooth settings
before you pair again.

## Privacy

Owly stores the text of your messages on its memory card, and you may carry it around with you. If
you turn on "Hide previews" in Settings, it shows only who sent a message until you open it. You
cannot reply to messages from Owly, because phones do not allow it over this kind of connection.
