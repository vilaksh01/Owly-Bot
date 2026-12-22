<h1 align="center"><img src="docs/images/brand/pages/changelog.svg" alt="Changes" width="100%"></h1>

## 1.1.0

The README and the other pages have new animated art, and each says what works today.

The first public version. It includes phone notifications (from an iPhone today, Android is planned), media controls, coding agent status and
approvals, computer shortcuts, alarms and timers, a to-do list and notes that sync with a folder,
voice notes, files, a calculator and a focus timer. You can write Lua programs and see changes live over Bluetooth or Wi-Fi, try them in a simulator,
add other people's, stop or remove them, and have one start by itself. You can
go through a short setup on a new device, reset it to factory settings, name and dress your owl, and meet other Owlys nearby.
There are also themes, wallpapers and screensavers. The computer bridge installs from Owly's web page or
from the release with one command, checked against a published checksum.

Also in this version: the splash shows at power-on, Settings returns to where you were, and the Apps screen
groups apps into Tools and More. Owl hoots replace the beeps for alerts, the eyes follow a push and the owl
notices how it is kept (upright, flat, upside down, on its side). Press, hold and drag apps into folders. Three more themes, wake by double tap after
the side button, and Remove accounts under Limits. The web page is cached between visits.

Also: ten languages (English, Spanish, French, German, Portuguese, Filipino, Indonesian, Chinese,
Japanese, Korean) with dates, months and weekdays in each, a Language setting, and fonts for the three
Asian languages made from the screens' own words. Large-key keyboard, and an emoji page on the keys.
Storage in Settings and Files shows the flash inside and the SD card with what is in each. The owl
reacts to a low and a full battery, to being plugged in, to music (with side lights that dance in the song's colours,
switched at the player), and to you coming back after days away. Wi-Fi sits above Bluetooth in Settings, and the
Devices panel has the same back arrow as every screen. Tones no longer freeze the screen, and
Settings keeps its place when you pick a tone. Files and Settings list the same storage.

The Playing screen has shuffle and repeat (off, all, one) where the player reports them, and a bar you
can drag or tap to jump to any second on a computer with the bridge; on an iPhone the times skip 15
seconds in apps that allow it. **Follow the beat** (off until you turn it on) makes the side lights
follow music playing in the room, found with the microphone, with a dot in the top bar while it
listens and nothing recorded. Windows offers to connect while **Pair a device** is open.

Screenshots: the camera in the control panel, or **Take one** on the web page, saves what is on the
screen as a small PNG in Pictures/Screenshots on the card, named `Screenshot_DATE-TIME.png` as on
Android. Tapping the banner opens the picture, and Files and the web page can show any PNG or
JPEG. The owl has a bedtime and a
number of hours it sleeps, in Settings > Home screen. The side lights follow music before an
agent that is merely working, so they keep dancing while Claude runs. A voice note or a played
recording takes the microphone from the beat listener, and it comes back afterwards.

Agents: stopping a turn with Esc no longer leaves it looking busy; helpers (subagents), failed steps
and compaction are shown; `owly.py doctor` checks the bridge, the device and the hooks and says how
to fix what is wrong; the Claude status line says **Owly off** when the bridge is not running; keys
such as the backtick of VS Code's Terminal now work on a Mac, and `/`, `-`, `[` and the like on
every system.

Nothing is silenced any more: Instagram and YouTube were quiet by default, and now every app alerts
like the rest, with the owl looking at each message as it arrives. The Clock no longer has its own
Focus tab, since Focus is an app.

Also in this version: **Weather** and a map (the place comes from you: the web page, `owly.py place CITY`, or
`owly.py place --here --follow` from the computer's own location service; Owly never guesses and never shows made-up
weather), **Cards** (up to eight QR codes: a business card, a website, an email, a note, your token use, your owl and your top
tracks; over forty templates grouped by occasion, each previewed before it becomes a card; Quick card for when you forgot
yours; nine colours in a light or a dark tone, four decorations, three text sizes, family-name-first for East Asian
names; always drawn so a phone can read them, with every number kept whole), **Play as a mouse** (lean to move, a key to click, the other to
right-click, a finger to scroll) as well as a game pad, a keyboard and swipes, bigger shuffle and repeat keys on
the player that appear only when the player will take them and say so when a change is refused, running agents
listed before stopped ones, the name of whoever made an app shown under it (`-- by: name`), a Credits screen and a
Build label (Official release or Community build) under Settings > About. Settings, Storage and Files open in about
a tenth of the time (they each took a second, because the size of the program was read back from flash every time), and any
page that takes over 80 ms to build now says so over USB. The repository gained design files
written from the firmware's own colours and grid, design guidelines, a feature list, a roadmap, a testing guide,
a troubleshooting page, automation notes, a community page, a hardware page, a page on the owl's 23 moods, notes on how we work on the code with eight decision
records, governance and support pages, a check that every source file carries its licence and copyright line, a check
of the web page's script and of every link between the pages, and a Makefile.
