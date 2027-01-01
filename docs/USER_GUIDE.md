<h1 align="center"><img src="../docs/images/brand/pages/docs-user-guide.svg" alt="Owly user guide" width="100%"></h1>

Hello, and welcome. This guide takes you from a new board to an owl that knows your habits. You don't have to read it all
at once. Do the first three parts, then dip into whatever you are curious about.

**Getting started**
- [Install](#install)
- [First five minutes](#first-five-minutes)
- [Pair](#pair)
- [Using it](#using-it)

**Your owl**
- [The owl](#the-owl)
- [Looking after your owl](#looking-after-your-owl)
- [Meeting other Owlys](#meeting-other-owlys)

**Every day**
- [Calls and clearing](#calls-and-clearing)
- [Music](#music-lights)
- [To-do, reminders and notes](#to-do-reminders-and-notes)
- [Weather and place](#weather-and-place)
- [Your computer at a glance](#your-computer-at-a-glance)
- [Cards](#cards)
- [Play](#play)

**With your computer**
- [The bridge](#the-bridge-mac-windows-linux)
- [Agents](#agents)
- [The deck](#the-deck)
- [Wi-Fi and the web page](#wi-fi-and-the-web-page)
- [Scripts and apps](#scripts-and-apps)

**Good to know**
- [What works where](#what-works-where)
- [Updates](#updates)
- [Starting again](#starting-again)
- [Privacy](#privacy)

## Install

The quick way: open the [install page](https://vilaksh01.github.io/Owly-Bot/install/) in Chrome or Edge on a computer, plug in
your Core2 with a USB cable, press **Install** and choose its port. If Owly is already on it, your settings and pairings stay,
unless you choose to erase it. (New: the page has not been tried with a board yet.)

Without a browser, download `owly-core2-full.bin` from the project's releases page and type:

    python -m pip install esptool
    python -m esptool --chip esp32 write_flash 0x0 owly-core2-full.bin

Careful: this wipes all saved settings and pairings. Use it for a new board, or to rescue one. If your Owly already
works, [update it](#updates) instead. (We haven't yet tried these two lines on a brand new unit.)

Would you rather build it yourself?

    cd firmware
    pio run -t upload

The screen stays still for a minute or two while it installs. Leave the cable in.

## First five minutes

The first time Owly wakes up, it asks your name and a name for your owl. Then it helps you connect your phone or
computer and offers to join Wi-Fi. You can skip any step, and the left circle takes you back. If you don't name your
owl, it picks a name for itself, such as Molly-owl or Growly-owl. To see these questions again, choose
**Settings > Set up again**.

**A memory card is worth having.** With a microSD card (FAT32) you also get voice notes, typed notes, files, apps and
your message history. Put it in before you switch on. Buy a known brand, Class 10 or better: cheap or worn cards can
freeze for a few seconds, and big files then fail to copy. Owly never formats your card. Alarms, timers, the to-do
list, music controls and notifications work without one.

**The clock.** An iPhone or a computer with the bridge sets it for you. If you only use Wi-Fi, pick your time zone in
**Settings > Date and time**, and change it when the clocks go forward or back. With no connection at all, switch
**Set automatically** off and type the time.

## Pair

Open Bluetooth settings on your phone or computer and choose your Owly. Each one has its own name, such as
**Owly 3A7F**. If Owly shows a six digit code, type it in.

| On | Steps |
|---|---|
| iPhone | Settings > Bluetooth > your Owly. Then tap (i) beside it and turn on **Share System Notifications**. |
| Android | Settings > Connected devices > Pair new device. |
| macOS | System Settings > Bluetooth > Connect. |
| Windows 11 | Open **Pair a device** on Owly (Devices panel, or Playing) with the PC nearby: Windows offers to connect in a pop-up. Or Settings > Bluetooth & devices > Add device. |
| Ubuntu | Settings > Bluetooth, or `bluetoothctl`: `scan le`, `pair`, `trust`, `connect`. |

Owly can talk to four devices at once, so your phone and computers can stay connected together.

**It won't reconnect?** If you pressed Disconnect on Owly, tap **Reconnect** or **Pair new** under Devices, or restart
Owly. If you told your phone to "Forget This Device", choose Owly again in the phone's Bluetooth settings and type the
code. If Owly isn't in the list, turn the phone's Bluetooth off and on.

**Two Owlys in one house?** The four character code (see **Settings > About**) tells them apart. For an Owly with the
code 3A7F, Bluetooth shows `Owly 3A7F`, its own hotspot is `Owly-3A7F` and its web page on your network is
`owly-3a7f.local`.

## Using it

Below the screen are three small circles. They work like buttons.

| | Left circle | Middle circle | Right circle |
|---|---|---|---|
| Home | Inbox | Apps | Do Not Disturb |
| In an app | Back | Home | The app's main action |
| Press and hold | Devices | Voice note | Screen off |

- Pull down from the top right for the control panel, or from the top left for notifications.
- Swipe sideways to go back or turn pages.
- The side button turns the screen off and on. After that, one touch won't wake it by accident: tap twice. Hold the
  button for one second to power off or restart. Hold it for four seconds to force it off.
- Tap the **torch** in the control panel to light the sides, and hold it to choose the colour and strength. Tap it again to
  switch it off. In battery saver the torch is dimmer and the lights that are only for show stay off. Set
  **Lights with screen on** to **On** to keep them in the gentler saver.
- Press and hold one of the three icons on Home to swap it for another.
- On Apps, press and hold an app, then drag it onto Tools or More to tidy it away. To bring it back, open the folder and
  drag it down to **Take out**. With more than six apps, swipe for the next page.
- Prefer to see them all at once? **Settings > Home screen > Apps > Bubbles** shows every app in one cloud. Drag or throw it,
  pinch to zoom, and tap an app to open it. A tap on an empty place shows them all, and another goes back. The app in
  the middle is named below, and the right circle opens it. Bubbles leave folders out, and your folders are still there in the grid.

The camera button in the control panel takes a **screenshot**. It is saved on the memory card in
**Pictures > Screenshots**. Tap the banner to see it. On the web page, **Screenshots > Take one** does the same, and you
need a card with some room on it.

**Make it comfortable.** **Settings > Language** has English, Spanish, French, German, Portuguese, Filipino, Indonesian,
Chinese, Japanese and Korean ([more](LANGUAGES.md)). **Settings > Keyboard** has **Standard** keys like a computer, and
**Large** keys in ABC order, which small fingers and tired eyes like better. The smiley key opens emoji.
**Settings > Storage** shows how full Owly and its card are.

**Settings > Storage > Back up to the card** keeps a copy of your settings, lists, alarms, cards, song counts and your owl's life in
`/owly/settings.owly`. **Restore and restart** puts it back: after a factory reset, or on another Owly with the same card. Wi-Fi
passwords and pairings are not in it. Anyone who has the card can read the file. A factory reset with **Also erase my files** erases it too.

## The owl

This is the part people love. The owl lives on the home screen and in the Night owl screensaver, and it notices things.

![Every face the owl makes](images/owl-faces.png)

| When | The owl |
|---|---|
| You pick it up while it is asleep | wants to play, but gets grumpy if you keep waking it or it is night |
| You shake it | gets dizzy, and cross if you shake it again |
| It lies face down, or it is late | goes to sleep |
| Nobody touches it | yawns, then looks for you if you are usually there at this time |
| Your coding agent needs you, finishes or is working | looks surprised, pleased or busy |
| The battery is low | looks tired and cold, and its side lights sigh red |
| You plug it in | closes its eyes and drinks |
| The battery is full | smiles, burps and sparkles |
| Music plays | puts on headphones and nods along |
| You come back after a day or more | is happy to see you, or says it missed you |
| It is warm, or messages pile up | pants, or gives you a look |

It hoots when you play with it, and now and then when you pick it up. At night it is quieter, and with Do Not Disturb on
it says nothing. You can silence it in **Settings > Sound and haptics > Owl sounds**.

The owl sleeps at night, like you. **Settings > Home screen > Owl** sets its bedtime (9 PM to 1 AM, at first 11 PM) and
how long it sleeps (5 to 10 hours, at first 7). Wake it and it grumbles. Would you rather see a clock on the home
screen? You can change that on the same page.

Its side lights follow its mood in the colours of your theme: quick when it plays, dim and slow when it sleeps, pink in love,
red when it is angry. **Settings > Display and lights** makes them stronger or turns them off.

The screensaver runs while Owly charges. You can let it run on battery too.

## Looking after your owl

Open the owl's screen and you will find three buttons.

- **Snack** feeds it. It gets hungry over the day and lets you know.
- **Dress** changes what it wears. Other owls see it dressed the same way.
- **Find owls** looks for other Owlys nearby.

Your owl starts with a cap. Its level goes up as you pet it and as your coding agents finish their work. New things to
wear appear as you go:

| Item | How to get it |
|---|---|
| Bow tie, glasses, scarf, headphones | Reach level 2, 3, 4 and 6 |
| Flower, party hat, crown | Meet 1, 3 and 10 different owls |

The pet screen also shows how many days you have had it. Owly learns when you usually use it and how long you have been
away. That stays on the device.

## Meeting other Owlys

This is off until you turn it on, in setup or in Settings. Then, when another Owly comes close, you see its owl's eyes
and **New owl spotted**, and you can wave back. **Find owls** lists who is around and roughly how far away. It guesses
the distance from the Bluetooth signal, so don't take it too seriously.

While this is on, Owly sends out your owl's name, colour and outfit, not your own name. Anyone nearby with a Bluetooth
scanner can read them. It uses some battery and stops in battery saver.

## Calls and clearing

When your iPhone rings, even from an app such as WhatsApp, Owly shows **Decline** and **Accept**, or **End call** while
you talk. The sound stays on the phone. Phones don't let a gadget like this mute a call, switch to speaker or reply to
messages. Android calls and notifications are planned.

Messages from your iPhone land in the **Inbox**, with a pop-up, a sound and the side lights (unless Do Not Disturb is
on). Swipe a message sideways to remove it. Messages that were already waiting when Owly connected arrive quietly. They
show in the language they were written in, as far as Owly has the letters.

**Something missing?** Owly shows everything the iPhone sends it. Check that the app is allowed under iPhone
Settings > Notifications, and that a Focus or the Scheduled Summary isn't holding it back.

**One app too chatty?** Add part of its bundle name (for example `com.instagram`) to `quiet_apps` in `owly/config.json`
on the memory card. Its messages still arrive, without the sound.

## Music lights

Play a song and the side lights dance, in colours picked from the song's name, while the owl nods in its headphones.
Turn this on or off with the note button on the player, or in **Settings > Display and lights > Music lights**. It obeys
the side lights switch, battery saver and Do Not Disturb.

Your phone only tells Owly the song's title, so at first the lights keep a rhythm of their own. Turn on
**Follow the beat** and Owly listens to the room through its microphone instead. The left lights follow the bass, the
right ones the higher notes, so drums and singing look different. A dot in the top bar shows that the microphone is
listening (with the screen off, the lights are your sign). No sound is kept, only how loud it was and when the beats
came. It pauses while Owly makes a sound itself, records or plays a voice note, or rings an alarm. It can't hear your
headphones or very soft music, and then the lights go back to their own rhythm.

### The player

The **Playing** screen has quieter, previous, play and pause, next and louder. With the bridge on a computer you can
drag the bar to any point in the song. An iPhone won't allow that, so tap the time on the left to go back 15 seconds, or
on the right to skip 15 ahead. That works in apps that allow it, mostly podcast and audiobook apps. Shuffle and repeat
appear when the player tells Owly about them (repeat goes off, all, one). On a computer this works with Music, Spotify,
and whatever `media-control`, `playerctl` or Windows can reach.

## To-do, reminders and notes

**To-do** holds up to 30 tasks. Open one to set a reminder. It rings whatever you are doing, with **Done** and
**In 10 minutes**.

**Notes** are short text files (Markdown) on the memory card. Read them on Owly and edit them a line at a time.

**Expenses** is a quick money diary: tap **Add expense**, type the amount and pick a kind. It shows today and this month,
and **Currency** changes the symbol. With a card, everything is also written to `expenses.csv`, which any spreadsheet can
open. It needs the clock to be set.

**Keep them on your computer too.** Pick a folder, with the bridge running:

    owly.py notes ~/Documents/MyVault/Owly     # an Obsidian vault, iCloud Drive, Dropbox...
    owly.py notes --off

Your tasks appear in `To-do.md` as check boxes, with reminders written like `(@2026-12-21 09:00)`. Your notes are the
other `.md` files. Edit on either side and the changes are joined. If both sides changed the same note, you get both
copies. A note you delete on Owly moves to a `.trash` folder, and notes over 4 KB stay on the computer only. To read
them on your phone, use the folder's own syncing (Obsidian Sync, iCloud, Syncthing). Owly can't write to Apple Notes,
Reminders or Google Keep.

## Weather and place

**Weather** shows the temperature and sky where you are, today's high and low, rain, wind, and a **Map** code that opens
your town in a maps app. Tap the temperature to switch between °C and °F.

Owly has no GPS and never guesses where you are, so you tell it once. Pick whichever is easiest:

- **Web page:** Owly's Wi-Fi, then **Home > Weather**, and type your town. The page fetches the weather every twenty
  minutes while it is open.
- **Computer with the bridge:** `owly.py place Paris`. Or `owly.py place --here` to use the computer's location, and add
  `--follow` to keep up as you travel. The first time on a Mac, run `~/.owly/owly-where` once in Terminal and choose
  Allow.
- **Phone:** open the web page in the phone's browser and type your town, or send it from an automation app
  ([Automation](AUTOMATION.md)).

Only the town's name, or two numbers, go to Open-Meteo, which needs no account. The reading is kept for a day.

## Your computer at a glance

**Computer** shows how busy the processor has been for the last three minutes, how full the memory is, and the battery. Below them
are the plan limits closest to running out: `5h` is the five-hour limit and `7d` the weekly one. Colour means look here: the
processor has been busy for a while, the battery or the memory is nearly used up, or a limit is at 80% or more.

- Touch the top to see your next computer, if more than one is connected.
- **Update the Owly bridge on it** means that computer has an older bridge: install it [again](#the-bridge-mac-windows-linux).
- Touch a limit to see all of them, and when they reset.

It needs the [bridge](#the-bridge-mac-windows-linux) running. The figures go to your Owly and nowhere else.

## Cards

A card is a QR code you hold up for someone's camera. Owly keeps up to eight: a **business card** (their phone adds you
in one tap), a **website**, an **email address**, a **note**, your **tokens** (what your coding agents really used in the
last five hours), your **owl**, and your **top tracks**.

- **Quick card** is for when you forgot yours. It shows your card at once, or asks for your name, number and email and
  makes one.
- **New** has over forty designs, sorted into **Work**, **Events**, **Personal**, **Kids** and more. Search by a word
  such as `dark`, `name tag` or `owl`.
- Hold a card in the list, or tap **Edit**, to change the layout, design, text size, colour (nine hues, light or dark),
  decoration, the order of your names, and any of the words. On the web page you can do the same with a real keyboard.

A name, number or address is never chopped in the middle. The line under the words shows how much room the code has
left. The code is always drawn dark on light and as big as it can be, so phones read it easily, and the screen stays
awake while you show it. A letter Owly can't draw (in a Chinese or Japanese name typed on the web page) shows as a box,
but it is still inside the code.

**Top tracks** counts what you really play, on Owly only. You can switch it off or clear it in **Settings > Sound**.

## Play

Owly can be a mouse or a game controller for your computer, tablet or phone. Open **Play** and tap **Start**. There is
nothing to restart, and your agents, messages and music stay connected.

Updating from an older Owly? Forget Owly in your Bluetooth settings and pair it again, once on each device. Until you
do, the computer or phone only knows Owly as a remote and ignores the mouse and the game pad.

**Choosing.** The name at the top left is who you are controlling. Tap it for the next one. The key beside it is what
you are doing: Mouse, or the thing to hold in a game. That is all you pick. Owly works out how to send it: as a mouse,
as a game pad, or as swipes for games you drag on (and for games on an iPhone, which ignores game pads like this one).

**The mouse.** The big area is a touchpad: slide to move, tap to click. Slide up or down the strip beside it to scroll.
**Left** and **Right** are under it. Hold **Left** and slide with another finger to drag.

**Games.** Pick the thing to hold: a steering wheel, a skateboard, a bat, a snooker cue, a runner or a plane. Or name
your game with the pencil and Owly picks. Tilt to steer and flick to jump or turn. The two round keys at the bottom are buttons, and the
middle one sets "straight ahead" to how you are holding Owly now.

**The cue.** Hold **Pull** on the screen. The cue draws back and gets stronger the longer you hold. Twist Owly for spin,
then let go to shoot. First lean Owly to put the pointer on the white ball. Owly then drags back and lets go, the way
you would with a finger.

**Calls and questions.** They still come through, and the controller pauses while you answer.

**Leaving.** Tap the cross, or hold the middle button.

**If it does not work**

- Nothing moves at all? Forget Owly on that computer or phone and pair it again.
- On an iPhone or iPad, turn on AssistiveTouch to use the mouse (Settings > Accessibility > Touch > AssistiveTouch).
- Some Windows games only accept Xbox controllers, or only a mouse or keyboard. Those will not follow the wheel.
- A game on a phone ignores the wheel or the bat? It only understands touch. Pick **Runner**, which swipes.
- There is no Start button or direction pad, so use the keyboard or screen for the game's menus.

Play is new. We have not tried every computer, phone and game yet ([Testing](TESTING.md)). Tell us what you find.

## The bridge (Mac, Windows, Linux)

The bridge is a small program on your computer. Owly needs it for coding agents, shortcut keys and song names. Setting
it up is one step, done once, and it asks before connecting to your coding agents or starting when you log in.

- **From Owly:** turn on Wi-Fi, open Owly's web page on the computer and choose **Use with this computer**.
- **Mac or Linux, no Owly needed yet:** paste this in a terminal.

      curl -fsSL https://github.com/vilaksh01/Owly-Bot/releases/latest/download/install-owly.sh | sh

- **Windows:** download `install-owly.cmd` from the releases page and run it.

The installers check what they download. If you like to read a script before running it, download it and open it first.
You can also set it up from a copy of this repository:

    cd bridge
    python3 -m venv .venv
    .venv/bin/pip install -r requirements.txt        # Windows: .venv\Scripts\pip
    .venv/bin/python owly.py run                     # leave running
    .venv/bin/python owly.py autostart               # optional: start at every login

If several Owlys are around, `owly.py device` lists them and `owly.py device 3A7F` picks yours. The bridge remembers.

**Stuck?** `owly.py doctor` checks everything and says how to fix it. If Claude Code's status line says **Owly off**, the
bridge isn't running. After updating Claude Code, install the hooks again.

| System | For shortcut keys | For song names |
|---|---|---|
| Mac | System Settings > Privacy & Security > Accessibility: allow the app that runs the bridge | `brew install media-control`. Without it: Spotify, Music and YouTube tabs |
| Windows | nothing | the installer adds it, or `pip install winrt-Windows.Media winrt-Windows.Media.Control` |
| Linux, X11 | `xdotool` | `playerctl` |
| Linux, Wayland (Ubuntu default) | `ydotool`, with `ydotoold` running | `playerctl` |

### Why Owly does not install the bridge by itself

A Bluetooth gadget must never be able to run programs on your computer. That is how attacks work, so no system allows
it, and Owly doesn't try. You install the bridge once, and after that it finds Owly by itself. A phone needs none of
this.

## Agents

A coding agent is an AI helper that writes and runs code for you, such as Claude Code. Connect it and Owly becomes its
messenger.

| Agent | How |
|---|---|
| Claude Code (terminal or VS Code) | `owly.py install claude` |
| Codex CLI | `owly.py install codex`, then run `/hooks` in Codex and trust them |
| Any command-line agent | `owly.py wrap --agent aider -- aider` |
| Scripts and automatic builds | `owly.py send --agent ci --state done --msg "build passed"` or `owly.py notify --title Build --body passed` |
| ChatGPT and Claude apps | Their phone notifications arrive with your other messages, and the deck can drive them on a computer |

Restart any session that was already open. **Agents** then lists your Claude Code sessions. Tap one to see how it is
getting on.

- **Live** shows what it is doing, newest first. Tap a line to read all of it.
- **Files** shows what changed since the last commit, and **Commits** shows recent history.
- **Actions** has Stop, Steer, Recap, Copy reply, Open project and Notify me.

**Stop** (tap twice) ends its turn at the next step. **Steer** sends it a message, ready-made or your own, which it
reads after the current step. A finished session isn't listening any more: bring its window to the front and use
**Shortcuts > Continue**.

With a real session we have seen the live view and Steer work. The other buttons have only been tried with a pretend
session so far (`test/device/test_agents.py`). The model and context numbers come from Claude Code's terminal status line. Owly
can't see Claude sessions that run in the cloud.

**Several accounts?** The bridge finds each one in `~/.claude`, `~/.claude-*` and `CLAUDE_CONFIG_DIR` (add more with
`OWLY_CLAUDE_DIRS`). **Agents > Usage** has a card for each. It reads only the account's email name, never your sign-in.

**Usage limits** need nothing extra. Claude's come from Claude Code itself. Codex's come from the session files it keeps on your
computer, on a Mac, Windows and Linux alike, so they are as new as its last answer. Only the figures are read, never your messages.
Both show under **Agents > Limits**. The mark on each bar is how much of the time has passed: a bar beyond it runs out before the
limit resets, and then the mark takes the colour of your theme. We have tried Codex's with made-up files so far. If an
older version of either gives no figures, CodexBar ([macOS](https://github.com/steipete/CodexBar),
[Windows](https://github.com/nesszer/Win-CodexBar)) can fill them in.

`install` saves a copy of your settings first, and `--uninstall` takes the hooks out. For one folder only, add
`--config-dir <folder>`.

## The deck

The deck is a set of shortcut buttons under **Agents > Deck**, or **Shortcuts** on the Playing screen. There are five
pages of six: AI chats and coding agents, everyday keys, VS Code, meetings, and apps such as Teams, Outlook, Calculator,
your browser and your files.

A shortcut goes to whichever window is in front, so look before you tap. Opening apps hasn't been tried on Windows or
Linux yet. Without the bridge you still get Mail, Calc, Files, Search and Web on the Playing screen, though which of
them work depends on the computer.

To make your own buttons, edit `~/.owly/actions.json` (created on first run). Each has a `label`, an `icon` and one of
`open` (an app, path or address), `keys` (`"mod+shift+o"`, where `mod` is Cmd or Ctrl), `type` (text, then Return) or
`run` (a command, whose output comes back to Owly).

## Wi-Fi and the web page

Open **Wi-Fi** on Owly, choose one of these, and scan the code.

| | Join your network | Owly's own hotspot |
|---|---|---|
| Use it when | you have Wi-Fi at home or work | there is none, or a guest network keeps devices apart |
| Your computer | stays online | leaves its network and has no internet |
| Open | the address or name on the Wi-Fi screen | the address on the Wi-Fi screen |

Joining your network is nicer. Some phones, Android ones especially, can't open a name like `owly-3a7f.local`: type the
number address instead. Wi-Fi stays off until you turn it on, even after a restart.

The page has five tabs. **Home** has a short **Get started** list, the bridge download for your computer, your town for
the weather and a box to send Owly a message. **Cards** edits cards, **Code** edits and runs apps live, **Files** looks
after the memory card, and **Settings** handles the device, saved networks and updates.

The page asks for a six digit PIN that changes every time. What you send is not encrypted, so use it only on a network
you trust. On battery, Wi-Fi turns off after 15 idle minutes.

## Scripts and apps

Now the fun part: teaching Owly something new. Its apps are written in Lua, a small language that is friendly to
beginners. Never written one? Start with the [seven short lessons](learn/README.md).

Edit on the web page under **Code**. With **Live** ticked, the app restarts shortly after you stop typing. On Owly
itself, **Scripts** lets you create, run, rename and delete them, and points at the line with a mistake.

**With your own editor**, and the bridge running, this runs the file on Owly every time you save:

    python3 bridge/owly.py watch ball.lua

No bridge? Use the address and PIN from the Wi-Fi screen:

    python3 bridge/owly.py watch ball.lua --host owly-3a7f.local

No Owly? `python3 tools/simulate.py ball.lua` runs it in your browser, with the mouse as your finger and the arrow keys
to tilt.

Plain scripts live in `/owly/scripts` on the card. Full screen apps live in `/owly/apps` and appear with the other apps.
A program can't load other code or reach into Owly's memory, and Back always gets you out. Three examples are waiting on
the card: `bounce.lua`, `sketch.lua` and `dice.lua`.

**Someone else's app.** `owly.py add` takes a file or an `https` address, shows you the program and sends it only if you
agree. An app can do anything Owly can, so read it first.

    python3 bridge/owly.py add https://example.com/rain.lua

**Run at start.** One script can start every time you switch on: **Scripts > More > At start**, or **Run at start** on
the web page. Owly skips it if it has just restarted after a crash. **Settings > Apps** shows what is running, with
**Stop**, and everything installed, with **Remove**.

**An icon for your app.** Put a square PNG with the same name beside it (`dice.png` for `dice.lua`, up to 256 px and
64 KB), or name a built-in one at the top of the script:

    -- icon: dice
    -- colour: #32D74B      (optional: Owly picks one)

Icons: `dice ball pencil heart star game music mic folder owl gear sun moon bell torch timer calc code wifi mail spark
speaker bluetooth palette computer`.

**The commands.**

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

Scripts don't check HTTPS certificates, so never send passwords or other secrets from them.

## What works where

| | iPhone | Android | Mac | Windows | Linux |
|---|---|---|---|---|---|
| Play, skip, volume | yes | yes | yes | yes | yes |
| Phone or computer notifications | yes | no | no | no | no |
| Clock sets itself | yes | web page or Wi-Fi | bridge or Wi-Fi | bridge or Wi-Fi | bridge or Wi-Fi |
| Shows what is playing | yes | no | bridge | bridge | bridge (`playerctl`) |
| Shortcut deck and actions | no | no | bridge | bridge | bridge |
| Web control page over Wi-Fi | yes | yes | yes | yes | yes |
| Owly's battery level shown by the phone or computer | not checked | not tried | not tried | not tried | not tried |

We have tested with an iPhone, a Mac, and the web page on a Mac. **We have not tried Android, Windows or Linux yet**, so
if you have one, you can be the first. An iPad, or a computer without the bridge, can use the music buttons.

Owly can show English and other Latin-based languages, Cyrillic, Vietnamese, Arabic, Persian, Hebrew, Chinese,
Japanese, Korean and emoji. It can't show Hindi or other Indian scripts, or Thai, yet.

## Updates

Owly always asks you on its own screen before it updates.

| From | How |
|---|---|
| Web page | Wi-Fi > open the page > **Update Owly** > choose `firmware.bin` |
| Memory card | Put it at `/owly/update.bin`, and Settings shows **Update on the card** |
| USB | `pio run -t upload` |

An official release only takes official updates over Wi-Fi or from the card. To put a version of your own on it, install it over
USB once; after that it takes your builds either way.

**The bridge** on your computer looks for a newer one on GitHub once a day, takes only one that is signed by the project, and starts
again by itself. If it could not look, it tries again in an hour. `owly.py update` looks at once, `owly.py update --off` stops it looking, and `--on` lets it again. A bridge from
before this was added has to be [installed](#the-bridge-mac-windows-linux) once more.

An update replaces only the program. Your settings, pairings, networks, card and apps stay. If a new version fails within
20 seconds of starting, Owly should go back to the old one. We have tried updating from the web page, which takes about
two minutes, but not yet from the card, nor the going back.

## Starting again

**Settings > About > Factory reset** makes Owly new again. It erases settings, pairings, Wi-Fi networks, lists, messages
and your owl. Notes, recordings and scripts on the card are kept unless you turn on **Also erase my files**. Turn that on
before you give an Owly away.

Your phone and computers still remember the old pairing, so remove Owly from their Bluetooth settings before pairing
again.

## Privacy

Owly keeps your messages on its memory card, and you may carry it around, so think about who might pick it up. **Hide
previews** in Settings shows only who wrote until you open a message. The microphone is used for voice notes that you
start and, only if you turn on **Follow the beat**, to find the beat of music. That keeps no sound.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
