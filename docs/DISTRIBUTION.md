# How Owly reaches people

A good device that nobody can get running does not help anyone. The distance between "I saw it" and "it is on my
desk, working" decides how far Owly goes, so this page is about shortening it. Each line says what exists, and what
is still to build.

## The path today

| Step | What exists |
|---|---|
| See it | The README, with pictures and an animation; the Hackster and Devpost write-ups |
| Get the firmware | `pio run -t upload` (needs PlatformIO and a cable); or the full image from a release ([user guide](USER_GUIDE.md#install)) |
| Get the bridge | One command for Mac and Linux, one file for Windows, or the web page Owly itself serves; checked against a published checksum |
| Check it works | `owly.py doctor` |
| Make something | Lua in the browser; templates for cards; the seven sketches |

## Where the friction still is

1. **Flashing needs a toolchain.** The biggest wall for a new owner. The fix is a flasher that runs in the browser
   (ESP Web Tools over Web Serial, in Chrome or Edge on Windows, Mac, Linux and Chromebooks): a page with an
   **Install** button, a manifest and the release image, hosted on GitHub Pages. Nothing to install.
   *Next to build.* The release workflow has the image; it needs to publish it, with the manifest, next to the page,
   because a browser may only read an image from the page's own address.
2. **The bridge is a Python script.** Good for hackers, a step for everyone else. It is packaged so that
   `pipx install owly-bridge` works once it is published to PyPI (`bridge/pyproject.toml`), and a Homebrew formula
   and a winget or Scoop manifest are the same idea for each system.
3. **Finding a first thing to do.** The empty screen after setup. Cards, Weather and the owl give something to
   show in a minute; a community app index will give something to run.

## Where people already are

- **M5Stack owners.** M5Burner lists community firmware for M5Stack boards, and M5Stack's own forums and shops reach
  everyone who has a Core2 in a drawer. A listing and a post cost little and reach the people most likely to try it.
- **People who run coding agents.** Claude Code, Codex and the editors around them. Owly's hooks are a small install,
  and "see what the agent is doing from across the desk" sells itself in a short video.
- **Makers and classrooms.** Hackster, Devpost, Instructables, YouTube, school clubs. A lesson plan and a classroom
  kit list (a board, a cable, an SD card, the seven sketches) make it easy for a teacher to say yes.
- **iPhone owners who like gadgets.** Notifications and calls on a small device is something an accessory can do on
  an iPhone that few can. It is a reason to share a photo.

## What spreads by itself

- **Cards.** A card that someone scans shows a code that leads to the project (the Tokens and Owl cards default to the
  project's page; a business card is yours alone). Every card at a meetup is an introduction.
- **Apps with a name on them.** `-- by: you` is shown under an app, so people who make apps are seen, and want to make
  another.
- **Templates and palettes** that people share as a picture of a screen.
- **Ports.** Each new board is a new community that already owns that board.

## How we will know it works

Not downloads. The number of people who got it running and said so: issues and stories filed, apps in the index,
boards ported, classes that used it. [TESTING.md](TESTING.md) and [STORIES.md](STORIES.md) are where that shows up.

## Doing it for a hardware launch

Pre-flashed units, a case and a card in a box, a page that says which phone and computer each feature needs, a
setup that finishes in five minutes, and a clear line on what is tried and what is not ([FEATURES.md](FEATURES.md)).
Honest limits sell better than promises, because the first review that finds a gap is the one that is believed.
