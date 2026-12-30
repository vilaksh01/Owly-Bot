<h1 align="center"><img src="../docs/images/brand/pages/docs-decisions.svg" alt="Decisions" width="100%"></h1>

The choices that shaped Owly, with the reason for each and what it costs. If you want to change one, read it first, then open an
issue or a draft pull request saying what you would trade. A decision can be replaced: add a new section that says so, and mark the
old one *replaced*.

## 1. The firmware is layers, with the logic in a core that needs no hardware

A device with a screen, three radios and a card is easy to tangle. A button handler reaches into the radio, the radio into the
screen, and then nothing can be tested without the device, which restarts every time it is used for a test.

So `core/` holds state, rules and text with no screen and no radio. `hal/` holds the board. `net/`, `services/`, `ui/`, `apps/` and
`script/` build on them, and each may use only the layers below it. `tools/check.py` enforces this. What a
lower layer needs from a higher one is given to it at the start, by `main.cpp`. Anything that can be decided without hardware is decided in `core/` and tested on a computer.

Most of the logic (cards, colour, text fitting, the owl, translations, the PNG writer) now has a test that runs in seconds with
sanitizers, and a port changes `hal/` and a pin table. The cost is some indirection.

## 2. People's apps are Lua, with hot reload

We want a child and a professional to make something in minutes, without a toolchain, and without being able to brick the device or
reach what they should not.

Apps and scripts are Lua, run in a sandbox that cannot load code or reach the firmware's memory, and they end with the Back gesture.
They are edited in a browser or an editor and restart shortly after each save. A mistake shows its line while the last good
version keeps running.

Anyone can write an app, and a bad one cannot take the device down. The calls are an interface that only grows. The cost is speed,
which is enough for a 320 x 240 screen.

## 3. The computer side is a package, handed out as one file

The bridge has to install on Windows, Mac and Linux from a link, and it has to match the firmware that hands it out. Several files,
or a choice of versions, is a way to get out of step.

Until December 2026 it was also written as one file, of 3,400 lines by then. Nobody could find their way in it, and every hook had
Python read all of it.

It is written as the package `bridge/owly_bridge/`, in modules of at most a few hundred lines. `bridge/pack.py` packs that into one
`owly.py`: a zip archive, which Python runs as it is. Owly's web page serves that file, the release carries it with a checksum, and
`bridge/pyproject.toml` packages the same source for people who prefer a package manager.

The install is as simple as before, the download is less than half the size, and a hook takes about half as long, because only what
a command needs is loaded. The cost is a build step, and that the file has to be unzipped to be read.

## 4. No accounts and no servers of ours

A device that watches your coding agents and carries your notifications sees private things.

Owly works between your own devices, and nothing goes to a service of ours because there is none. The few things that use the
internet (weather from Open-Meteo, the bridge's installer) send only what they must, and say so. The microphone is off until you ask
and keeps only a level. Listening history stays on the device and can be cleared.

Trust is simple and nothing can be switched off from afar. The cost is that anything that wants an account, such as sync between
phones or a marketplace with ratings, has to be built from files and links, or not at all.

## 5. An open protocol of JSON lines, only ever added to

Anything should be able to talk to Owly: a shell script, a build, another board. And whatever we ship will be depended on, exactly as
it behaves.

Messages are one JSON object per line, over a Bluetooth UART service or USB, under 6000 bytes, and described in
[PROTOCOL.md](PROTOCOL.md). New fields are optional, a receiver ignores what it does not know, and a message is never given a new meaning.

Old bridges keep working with new firmware, and the other way round. The cost is carrying a few fields we would name differently today.

## 6. The screen is drawn with flat colours and few objects

Blending, clipping masks and hundreds of objects are cheap on a phone and costly on a small processor. The first version of the
cards screen took long enough to stop the side lights.

Screens use flat fills, with no alpha, no clipping masks and no shadows. A long list is grouped or searched, not drawn whole, and an
animation redraws only its own corner. A page should build in under 80 ms, and the firmware prints any that does not.

Everything feels immediate, and a slow page shows up the day it is written. That is how three pages that took a second each were
found. The cost is some visual restraint, which [DESIGN.md](DESIGN.md) turns into a style.

## 7. Colours are made from a hue at fixed steps, and measured

A list of hand-picked hex codes drifts. Some palettes are dull, some are hard to read, and every new one is an argument.

A card's palette is a hue at fixed lightness and chroma steps in OKLCH (`core/look/colour.cpp`), in a light and a dark tone. The tests
require 7:1 contrast for words on paper and 4.5:1 for marks. The screen's themes keep one accent and neutrals.

Nine hues in two tones look alike and always read. A new palette is a hue, not an opinion. The cost is that a colour we like but
that fails the measure is not allowed.

## 8. Every word on screen goes through one translation table

Hard-coded English cannot be translated, and translations scattered around the code go stale.

Every string on screen is a key in `core/lang.cpp` with nine translations, in the wording phones use. The fonts for the three Asian
languages are built from the table, so `tools/check.py` fails when a word has a letter with no picture. Numbers and addresses are
fitted to the space, not translated.

Ten languages work everywhere and a missing word is caught. The cost is that a new string means nine translations, and a name typed
in a script the fonts do not have shows as a box on the screen, though the QR code still carries it.

## 9. One shared state, touched by one task

`st` (what Owly knows), `cfg` (your settings) and `np` (what is playing) are plain global structs. Globals get a bad name when any
code can change them at any moment. The usual cure, passing the state to every function, puts one more argument on almost every call
here and stops nothing: there is one device, and one state.

What causes real faults is two tasks at once. So only `loop()`, and what it calls, touches these three. Bluetooth, the lights,
sound, Lua and the panel run in tasks of their own and talk to `loop()` through queues, atomics and short locks. The emulator runs
the same tasks as threads, so ThreadSanitizer can look for a break of this rule.

The screen and the radio never see half a change, and there are no locks to forget in an app. The cost is that a task needs a queue
for what a direct read would do, and that a function does not show in its arguments what it reads.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
