<h1 align="center"><img src="../docs/images/brand/pages/docs-testing.svg" alt="Worth testing" width="100%"></h1>

Owly has been used by its author on a Core2 with an iPhone and a Mac. Everything else rests on what the
standards say, so the most useful thing anyone can do is try it and tell us. A report of "it did not work, here
is what I saw" is as good as a success.

## What to try

| You have | Try | Look for |
|---|---|---|
| **Android phone** | Pair Owly; play music; use the Music screen | Do play, skip, volume and mute work? |
| **Android phone** | Play mode as a mouse and as a game pad | Does the pointer move, click, scroll? |
| **Windows PC** | The bridge installer; **Pair a device** on Owly (a Swift Pair pop-up should appear) | Does the installer finish? Does it connect? |
| **Windows PC** | Agents with Claude Code; `owly.py place --here` | Do approvals reach Owly? Does it find your place? |
| **Ubuntu or another Linux** | The bridge; `playerctl` for titles; `owly.py place --here` (needs GeoClue) | Titles, seek, volume, location |
| **iPhone** | Cards: scan a business card with the Camera app; Play mode with AssistiveTouch | Does Contacts offer to add it? Does the pointer move? |
| **Any phone** | Scan a card, a Map code and the Credits code | Does each open the right thing? |
| **Mac** | `owly.py place --here` (allow the helper once) and `owly.py doctor` | Does the weather match where you are? |
| **A game** | Play mode as a game pad or keys | Which game, which controls felt right? |
| **Another board** | [PORTING.md](PORTING.md) | What did you have to change? |

## How to tell us

Open an issue with the **Bug** template, or the **Story** template if it worked. Say the board, the computer or
phone (and its version), what you did and what you saw. `owly.py doctor` output is useful for anything about the
bridge, and Settings > About > Build says which firmware you have. Please leave out names, messages and anything
private.

## Checks that run on every change

`make check` (or `python3 tools/check.py`): the logic tests with the memory checks on, the bridge tests, a
firmware build where warnings are errors, static analysis, the layer rules, the fonts, the design files and the
credit. What those cannot cover is listed in [RELIABILITY.md](RELIABILITY.md).

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
