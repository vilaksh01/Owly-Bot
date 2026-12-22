# How we engineer Owly

Owly is meant to be on a desk for years, by many hands, on boards we have not seen yet. These are the rules that keep
it that way. They are not original: they are the lessons of long-lived codebases, and in particular of *Software
Engineering at Google* (Winters, Manshreck and Wright), which this page leans on and which we recommend. Where a rule
can be checked by a program it is, in [`tools/check.py`](../tools/check.py); where it cannot, it is in the review
checklist below.

## The ideas behind the rules

- **Engineering is programming, integrated over time.** Code that will live a long time is designed to be changed:
  small layers, tested logic, no clever shortcuts. We decide what to build by the life it will have, not by how quickly it
  can be typed.
- **Optimise for the reader.** Code is read far more often than it is written. Names say what, comments say why, and
  a function does one thing.
- **Every observable behaviour will be depended on** (Hyrum's law). The message protocol, the bridge's commands, the
  files on the card and the saved settings are interfaces, whether or not we meant them to be. Change them only on
  purpose, and additively.
- **Rules must pay for themselves.** A rule exists because breaking it hurt. Not everything is a rule; when a rule is
  needed, a program enforces it so that nobody has to nag.
- **If you liked it, put a test on it.** A feature without a test is a feature we are not sure we have.
- **Write things down.** Decisions go in [`docs/adr/`](adr/README.md), so the next person can see why, and can change
  it knowing what they are trading.
- **Bias is the default.** A device used by children and grandparents, in Seoul and in São Paulo, is designed for them
  on purpose: ten languages, large text, name order, contrast that is measured.

## Structure

The firmware is layers, each allowed to use only those below it ([ARCHITECTURE.md](ARCHITECTURE.md)). Logic that needs no
hardware lives in `core/`, where it is tested on a computer in seconds; hardware lives in `hal/`; screens in `ui/` and `apps/`.
`tools/check.py` fails on a layer break, and the list of known exceptions may only get shorter. A new layer or file
needs a second use or a test. The computer side is one file, because the device hands it out: one version, nothing to
get out of step ([ADR 3](adr/0003-bridge-is-one-file.md)).

## Style

| | |
|---|---|
| **C++** | [`.clang-format`](../.clang-format) (Google style, 120 columns, 2 spaces); run it on the lines you change. `camelCase` functions, `PascalCase` types, `UPPER_CASE` constants. No exceptions, no RTTI. Warnings are errors |
| **Python** | 3.9 or newer, tested in CI on 3.9 and on 3.12 (Mac, Windows). Standard library first; the only third-party packages are `bleak` and `pyserial`. Four spaces, a one-line docstring on every function that is not obvious, pure functions for anything testable |
| **Lua** | The seven [examples](../examples) are the style: a header comment saying what and by whom, short functions |
| **Markdown** | One purpose per page, written for its reader, sentence-case headings, relative links (checked), no walls of text |
| **Comments** | Say *why*, briefly. Never repeat the code. A comment that is wrong is worse than none |
| **Commits** | Imperative present tense: what changed and why, one change each |
| **Files** | Every first-party source file starts with its `SPDX-License-Identifier` and copyright line (checked) |

Editors are told the basics by [`.editorconfig`](../.editorconfig), so nobody has to remember them.

## Testing

We keep a pyramid: many fast tests, fewer slow ones, and a few that need the real thing.

| Size | What | Where | Runs |
|---|---|---|---|
| **Small** (one process, no I/O) | The logic of the firmware (the calculator, the owl's mind, cards, colour, text fitting, the PNG writer, translations), with the address and undefined-behaviour sanitizers on; the bridge's pure functions | `firmware/test/host_tests.cpp`, `test/test_bridge.py` | every change, a few seconds |
| **Medium** (files, a fake device) | The installer, the note sync, the daemon with a stand-in link, the example Lua programs in the simulator | `test/test_installer.py`, `test/test_notes.py`, `tools/simulate.py --check` | every change |
| **Static** | `-Werror` build, cppcheck, layer rules, size budget (90% of the update slot), the fonts, the design files, the credit, the web page's script, the documentation links, secrets | `tools/check.py` | every change, in CI |
| **Large** (the real device) | Pressing every screen over USB and checking `audit` for text that is cut off or overlaps, reading a screenshot's QR code back, page build times | `test/*_e2e.py` and the verification sessions | before a release, by hand: it restarts the device |

Rules for tests, which we follow and review for:

- **Test behaviour, not methods.** Name a test for what should happen ("a phone number breaks at a space, never inside a
  number"), and check the result, not how it was reached.
- **No logic in tests**, and a failure message that says what was wrong.
- **Prefer the real thing, then a small fake, then a stub.** Stubs make tests brittle; the bridge tests use fakes for the
  network and the clock and real code for everything else.
- **A bug gets a test before it gets a fix.** The fix is the test turning green.
- **A flaky test is a bug.** If it fails sometimes it is fixed or deleted, not retried. (The SD card is the one honest
  exception: it refuses a write now and then, so the firmware verifies and retries, and [RELIABILITY.md](RELIABILITY.md) says so.)
- **Tests that touch the device are not run in CI**, because they restart it. They are written so that anyone can run
  them, and each prints what it checked.

## Review

Every change is reviewed, by a person, for the three things a review is for: that it is **correct**, that it can be
**understood** by someone who did not write it, and that it is **consistent** with the code around it. The author's job is a
small change (one idea, a few hundred lines at most), a description that says what and why, and the picture or output that proves it.

A reviewer asks:

1. Does it do what the description says, including when something goes wrong (no card, no Bluetooth, a full disk, an empty list)?
2. Is there a test, and would it fail without the change?
3. Is the logic in `core/` and the hardware in `hal/`? Any new layer or file with a reason?
4. Do words on screen go through the translation table, and do numbers and addresses fit without breaking?
5. Does a screen build in under 80 ms, draw with flat colours, and pass `audit` in a dark theme and on e-paper?
6. Does it change an interface (the protocol, the bridge's commands, the files on the card, saved settings)? If so, is that additive, documented, and in the changelog?
7. Is every new dependency needed, licensed compatibly, and in `THIRD_PARTY_NOTICES.md`?
8. Is it kind to the next reader? Names, comments that say why, a doc if a person would need one.

Feedback is about the code, in plain words, with a reason. Everyone's change is welcome; the aim is to land it, better.

## Interfaces and change

- **The message protocol** ([PROTOCOL.md](PROTOCOL.md)) is additive: new fields are optional, a receiver ignores what it
  does not know, and a line stays under 6000 bytes. A message is never repurposed.
- **Saved data** only grows at the end: the settings struct, the lists, the launcher and theme tables are positional,
  so a new item goes last and old saves still load.
- **Deprecation** is announced in the changelog, kept for a release, and then removed. Removing is harder than adding, so
  we add less.
- **Dependencies** are contracts: each one is pinned, licensed, listed, and justified. A small amount of our own code is
  often cheaper than a large library we then have to track.
- **Releases** are tagged, built by the release workflow from a clean checkout, and carry SHA-256 checksums and a
  build attestation ([ATTRIBUTION.md](ATTRIBUTION.md)).

## Budgets we hold ourselves to

| | Budget | Enforced by |
|---|---|---|
| A page builds in | under 80 ms (the firmware prints any that is slower) | `ui: page N took M ms` over USB |
| Firmware size | under 90% of the update slot | `tools/check.py` |
| Free internal RAM at idle | about 95 KB or more | the `mem` command, [RELIABILITY.md](RELIABILITY.md) |
| A touch target | at least 44 px | `audit`, [DESIGN.md](DESIGN.md) |
| Words on paper, small marks | 7:1 and 4.5:1 contrast | `firmware/test/host_tests.cpp` |

## Security and privacy

No accounts and no servers of ours. The microphone is off until asked and keeps only a level. The web page needs a PIN
and is for networks you trust. The bridge runs only actions its owner wrote, and an agent's request can be approved from
the device only if it can be read whole there. Keys and tokens are scanned for on every change. Report a problem to
[SECURITY.md](../SECURITY.md).

## Done means

The change is small and reviewed; it has tests; `make check` passes; every screen it touches has passed `audit`; the
user guide and the changelog say what a person needs to know; and there is a picture or a number that shows it works.
