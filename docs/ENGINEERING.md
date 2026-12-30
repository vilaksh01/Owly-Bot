<h1 align="center"><img src="../docs/images/brand/pages/docs-engineering.svg" alt="How we work on the code" width="100%"></h1>

Owly is meant to sit on a desk for years, and to be changed by many people. These are the rules that make that
easier. Where a program can check a rule, `tools/check.py` does. The rest is what a reviewer looks for.

Much of this comes from *Software Engineering at Google* by Winters, Manshreck and Wright, which is free to read online
and worth your time.

## Question it first

Read your own plan the way the toughest reviewer would, before you write it. Then write down the answers that matter.

1. **What is the cause?** Follow the problem back to where it starts. Making a needless step cheaper is not the same as removing it.
2. **What does the library or the chip already do?** Read its source or its manual before adding to it.
3. **What is the simplest thing that would work?** Name one other way and say why it lost.
4. **What would an expert in this attack?** Answer it, or change the plan.
5. **What does the number say?** Measure the parts before and after, on a device, with real content. Keep a change only if the gain
   is clear, and publish the results that did not improve too.
6. **What do we not know?** Say so. "Not measured" is an answer; a guess dressed as a fact is not.

When someone outside finds a better way, thank them, check it, and add a line here.

| We did | The better question | What we learned |
|---|---|---|
| Skipped sending rows that had not changed | Why were they drawn again at all? | Pages were rebuilt whole on any news. LVGL already tracks what changed, if widgets are updated in place. Asked by readers of r/esp32 |
| Sped the touchpad up by the distance moved since the last look | Does it depend on how often we look? | It did, so looking more often made the pointer slower. Speed is distance over time |
| Changed a page in place and tested it with random news | What did building it again also do? | It set the evening colours and the music icon. The test missed both: when only the picture differed it looked again, at a page already built again. Plant a bug of each kind and see the test fail |
| Added each test command as one more `else if`, until there were over 70 | What does the next one cost whoever reads it? | `call on` never ran, because an earlier test for `call NAME` took it, and nobody could see that in 310 lines. A table with one line for each, and a test for how names are matched. Pointed out by a reader |
| Kept a list of places allowed to break the layer rule, to be fixed later | What stops us fixing it today? | The list got no shorter, and one file on it grew to 2,260 lines. Handing each layer what it needs at the start emptied it |
| Kept the computer side in one file, because people download one file | Does the source have to look like the download? | It does not: a build step packs a package. The rule had grown to 3,400 lines that few would read. The first review of it only split its long functions, and defended the file. Asked twice by the maintainer |
| Started announcing Owly again after each connection, once, from the callback | What if that one try fails? | It did, about one time in three when Owly restarted while a computer was connecting, and the bridge then searched for ever. A state that has to hold is checked and restored, not set once. The test on a device found it |
| Tried 149 broken messages by hand and called bad input handled | Who thinks of the 150th? | A program does. Told to keep each message well formed and put one absurd value in it, it found in under a minute that a song of 1e19 seconds reached the arithmetic of the seek bar. Changing bytes at random had found nothing in 48,000 tries: most of them are refused as broken JSON |
| Saw one of 19 device tests fail, and pass on the next 36 tries | Why did it fail that once? | Most likely the test's own tap: it was timed from the moment its command arrived, so one sent while Owly was busy could end before the glass was looked at, as a new test shows. It now comes down when it is first looked at. Trying again until it passes would have hidden that |
| Measured Home 4 ms slower after moving code between files | Did the code get slower, or only move? | The compiled code of the drawing library and the owl was the same to the byte. Where it lands in flash changes how it fits the cache, so a difference this small needs the machine code compared before anybody is blamed |
| Checked the layers by their `#include` lines, and called them free of exceptions | What does the compiled code call? | A low layer can declare a function that a high one supplies. `core/` and `services/` leaned on `main.cpp` and the fonts that way, and the rule itself let services and screens use each other. `check.py` now reads the compiled files too |
| Added a few variables, and the firmware no longer linked: 16 bytes too many | What fills that memory? | The fixed part of the internal RAM had under 100 bytes left, and nothing said so. A table read once at the start held 2.3 KB of it for good |

## Structure

The firmware is layers, and each layer may use only those below it ([ARCHITECTURE.md](ARCHITECTURE.md)). Logic that needs
no hardware lives in `core/`, where it is tested on a computer in seconds. Hardware lives in `hal/`, and screens in `ui/`
and `apps/`. `tools/check.py` fails on a layer break, and there are no exceptions. A new layer or
file needs a second use or a test.

The computer side is the package `bridge/owly_bridge/`, laid out in [ARCHITECTURE.md](ARCHITECTURE.md#the-computer-side) and
handed out as one file ([decision 3](DECISIONS.md#3-the-computer-side-is-a-package-handed-out-as-one-file)).

## Style

| | |
|---|---|
| C++ | [`.clang-format`](../.clang-format): Google style, 120 columns, 2 spaces. Run it on the lines you change. `camelCase` functions, `PascalCase` types, `UPPER_CASE` constants. No exceptions, no RTTI. Warnings are errors |
| Python | 3.9 or newer, and CI tests 3.9 and 3.12. Standard library first: the only third-party packages are `bleak` and `pyserial`. Four spaces, a one-line docstring on any function that is not obvious |
| Lua | Follow the [examples](../examples): a header comment saying what it does and who wrote it, and short functions |
| Markdown | One purpose per page, plain words, relative links (checked) |
| Comments | Say why, briefly. Do not repeat the code. A wrong comment is worse than none |
| Commits | Imperative, what changed and why, one change each |
| Files | Every first-party source file starts with its `SPDX-License-Identifier` and copyright line (checked) |

[`.editorconfig`](../.editorconfig) tells editors the basics.

## Tests

| Size | What | Where | When |
|---|---|---|---|
| Small | The firmware's logic (calculator, owl, cards, colour, text fitting, PNG writer, translations, what an iPhone sends) with the address and undefined-behaviour sanitizers; the bridge's functions | `firmware/test/`, a file for each file of `core/`; `test/` | every change |
| Medium | The pages that show news, kept up to date against the same pages built from nothing, in the emulator | `test/emulator` | every change, in CI |
| Medium | A tap that arrives while Owly is busy | `test/emulator` | every change, in CI |
| Medium | Messages no computer would send, made up by libFuzzer and given to the whole firmware in the emulator, with the memory and arithmetic checks on. An input that broke it is kept in `test/fuzz/found` and tried again each time | `make fuzz` | every change for a minute, in CI. Longer after a change to `protocol.cpp` |
| Medium | The installers, note sync, the real hook command against a daemon with a stand-in link, the Lua examples in the simulator | `test/`, `tools/simulate.py --check` | every change |
| Static | A `-Werror` build, cppcheck, layer rules, no hardware named outside `hal/`, no function with more than 25 ways through it, size, fonts, design files, credit, the web page's script, doc links, secrets, ruff and shellcheck | `tools/check.py` | every change, in CI |
| Coverage | How much of the logic and of the bridge the tests run, by line and by branch. It may not fall below the floors in the script | `make coverage` | every change, in CI |
| Real device | Pressing every screen over USB, checking `audit` for cut-off or overlapping text, reading a screenshot's QR code back, page build times | `make device` | before a release, by hand |

How we write them:

- Name a test for what should happen ("a phone number breaks at a space, never inside a number") and check the result, not how it was reached.
- No logic in tests, and a failure message that says what was wrong.
- Use the real thing if you can, then a small fake, then a stub. The bridge tests fake the network and the clock and run the real code otherwise.
- A bug gets a test before it gets a fix.
- A test that fails sometimes is a bug. Fix it or delete it, do not retry it. The one exception is the SD card, which refuses a write now and then; the firmware verifies and retries, and [RELIABILITY.md](RELIABILITY.md) says so.
- A random test uses `testRandom()`, or a seed of its own, so it does the same on every computer.
- A test never uses the network, your settings or your files. It gets an empty folder, a free port and a made-up home.
- Tests that touch the device are not run in CI, because they restart it. Each one prints what it checked.

### Choosing what to test

The methods are those of ISO/IEC/IEEE 29119-4, the international standard for choosing tests. We use them; nobody has certified
Owly against it.

| Method | Use it for | Example |
|---|---|---|
| Boundary values | Anything with a limit: at it, and one past it | `gauge_test.cpp`: a saved figure 14% off is kept, 15% is not |
| Equivalence classes | Input that falls into kinds: one of each, the invalid ones too | `test_limits.py`: the ways Claude Code writes a time |
| Decision table | Several conditions with an order | `owl_mind_test.cpp`: what comes first for the owl |
| State transitions | What depends on what came before | `test_sessions.py`: an old stop does not hit the next task |
| Scenario | A whole use, over its real length | `gauge_test.cpp`: four hours of discharge |
| Random and fuzzing | Anything read from outside | `phone_messages_test.cpp`, `make fuzz` |
| Branch coverage | Finding what the others forgot | `make coverage` |

To see whether the tests notice a mistake, make one: change a `<` to a `<=` and run them. If they still pass, a test is missing, or
the line is not needed.

## Review

A reviewer reads for three things: is it correct, can someone who did not write it follow it, and does it match the code around it.
The author's part is a small change (one idea, a few hundred lines at most), a description of what and why, and a picture or output that shows it works. A reviewer asks:

1. Does it do what the description says, including when something goes wrong: no card, no Bluetooth, a full disk, an empty list?
2. Is there a test, and would it fail without the change?
3. Is the logic in `core/` and the hardware in `hal/`? Is any new layer or file needed?
4. Do words on screen go through the translation table, and do numbers and addresses fit without breaking?
5. Does a screen build in under 80 ms, use flat colours, and pass `audit` in a dark theme and on e-paper?
6. Does it change an interface (the protocol, the bridge's commands, the files on the card, saved settings)? If so, does it only add, and does the changelog say so?
7. Is each new dependency needed, licensed compatibly, and listed in `THIRD_PARTY_NOTICES.md`?
8. Will the next reader follow it? Names, comments that say why, a doc if a person would need one.

Say what you think about the code, in plain words, with a reason.

## What stays stable

- The message protocol ([PROTOCOL.md](PROTOCOL.md)) only grows. New fields are optional, a receiver ignores what it does not know, a line stays under 6000 bytes, and a message is never given a new meaning.
- Saved data only grows at the end. The settings struct, the lists, the launcher and the theme tables are positional, so a new item goes last and old saves still load.
- Something to be removed is announced in the changelog, kept for a release, then removed. Removing is harder than adding, so we add less.
- A dependency is pinned, licensed, listed and has a reason. A little code of our own is often cheaper than a large library we then have to follow.
- Releases are tagged and built by the release workflow from a clean checkout, with SHA-256 checksums and a build attestation ([RELEASE.md](RELEASE.md#check-a-download)).

## Budgets

| | Budget | Checked by |
|---|---|---|
| A page builds in | under 80 ms (the firmware prints any that is slower) | `ui: page N took M ms` over USB |
| Firmware size | under 90% of the update slot | `tools/check.py` |
| Free internal RAM at idle | about 95 KB or more | the `mem` command, [RELIABILITY.md](RELIABILITY.md) |
| A touch target | at least 44 px | `audit`, [DESIGN.md](DESIGN.md) |
| Text and small marks | contrast of 7:1 and 4.5:1 | `firmware/test/core/data/cards_test.cpp` |

## Security and privacy

There are no accounts and no servers of ours. The microphone is off until you ask, and keeps only a level. The web page needs a
PIN and is meant for networks you trust. The bridge runs only actions its owner wrote, and an agent's request can be approved
from the device only if it can be read in full there. Keys and tokens are scanned for on every change. Report a problem as
[SECURITY.md](../SECURITY.md) says.

## Done

The change is small and reviewed, it has tests, `make check` passes, every screen it touches has passed `audit`, the user
guide and the changelog say what a person needs to know, and there is a picture or a number that shows it works.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
