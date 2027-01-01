<h1 align="center"><img src="../docs/images/brand/pages/docs-reliability.svg" alt="Reliability" width="100%"></h1>

What keeps Owly from freezing, and the numbers behind it. `tasks` over USB prints the table below
for the running device; the figures here were read on a Core2 with Bluetooth on, then with the
Wi-Fi hotspot on.

## Tasks

| Task | Priority | Core | Stack left (idle / Wi-Fi on) | Notes |
|---|---|---|---|---|
| `loopTask` (screen, input, apps) | 1 | 1 | 2.9 KB / 2.5 KB of 8 KB | Fed by the loop watchdog (5 s) |
| `ble-worker` (long Bluetooth jobs) | 1 | 0 | 4.3 KB of 6 KB | Work is queued by the radio callbacks |
| `lua` (one script at a time) | 1 | 0 | measured when it ends, see below | Memory cap; yields every 40 ms; can be stopped |
| `rec` (microphone) | 4 | 0 | not running when idle | Above the app tasks so no samples are lost |
| `nimble_host` (Bluetooth) | 21 | 0 | 1.4 KB | Owned by the library |
| `btController`, `wifi` | 23 | 0 | 2.0 KB, 4.9 KB | Owned by the libraries |
| `tiT`, `sys_evt`, `esp_timer` | 18, 20, 22 | 0 | 1.8, 1.6, 2.5 KB | Owned by the libraries |

The radio stacks sit above everything Owly runs, and the work Owly does for them is queued, so a
slow screen cannot starve a connection. The one task with a higher priority than the loop that
Owly starts is the microphone, which only copies samples. A script's end prints
`script: NAME ended, N bytes of stack never used`; read it over USB after running yours.

## Rules the code follows

- **No interrupt handlers of our own.** Everything hardware-timed goes through the drivers. Nothing
  here runs in interrupt context, so there is no shared state to protect against one.
- **Between the two cores**: queues (events, jobs, sound effects), mutexes (the script's frame and
  log), and atomics (the script's flags, the recorder's ring). Plain `volatile` is not used to
  publish data. The recorder was moved off it.
- **Queue sends from callbacks never wait long**: zero ticks, or 50 ms from the Bluetooth host, and a
  full queue drops the newest item rather than blocking the radio.
- **A stuck loop restarts the device**, and the next start records which task was stuck in
  `/owly/crashes.txt`. A new version that does not stay up is rolled back.
- **Memory**: anything over 16 bytes goes to external RAM, and starting Wi-Fi is refused below
  52 KB of internal RAM, because the driver crashes instead of failing. Buffers that are only
  needed now and then (the microphone's, the recorder's, the screenshot's) are made when used and
  given back. Read on a Core2: 105 KB of internal RAM free at rest, 66 KB with the hotspot on, 92 KB
  once it is off again. Three laps of sixteen screens, three hotspot cycles and two of the beat
  listener left it where it began, to within about 150 bytes per hotspot cycle, with no restart.
- **One microphone**: it shares wires with the speaker. The beat listener lets go before the
  speaker starts, before a voice note is recorded or played, and waits 2.5 s after any of them.
- **Input**: the bridge, the web page and the USB commands are parsed with a length limit and range
  checks. `make fuzz` gives the messages of a computer absurd values, thousands a minute, with the memory checks on, and
  the logic tests do the same with what an iPhone sends. The web page's requests are not fuzzed yet.

## Records

`make record` tests a release on a real Owly and writes down the result, one page each time, in [records](records/). A release fails on a
crash, a restart nobody asked for, a start that takes more than 15 seconds, a computer that is not connected again within a
minute, more than 4 KB of internal memory gone after four hours, or a task that comes near the end of its stack.

## What has not been proven

- There is no worst-case execution time analysis. Timing is measured, not proven: a full screen
  takes 40 to 78 ms and a page opens in 50 to 158 ms (`bench`).
- The two library stacks with the least room are `nimble_host` (1.4 KB) and `loopTask` (2.5 KB).
  Both have held under every flow tried, but the margin is a measured one.
- Serving a large file over the web page blocks the loop for as long as it takes, with the loop
  watchdog switched off for that time. The screen does not redraw meanwhile.
- The tests follow the methods of ISO/IEC/IEEE 29119-4 but are not certified. Coverage is by line and branch. The stricter kind
  that safety standards ask for (MC/DC) is not measured, and the screens, radios and drivers are outside it.
- No MISRA-style static rules are checked. `cppcheck` and the compiler's `-Werror` are.

## Screenshots and the card

The SD card shares a bus with the screen, and a write now and then is refused or comes back short. A screenshot is
therefore written from a copy in internal RAM after waiting for the display to finish, read back, and checked chunk by
chunk against its checksums; if anything is wrong it is removed and tried again, up to three times. In testing
(about a dozen pictures) roughly one in three needed a second try, and none was kept damaged. The reason is still
not understood, which is why the check exists: Owly says **No screenshot** rather than keep a bad file. A picture
of a flat screen is a few KB, a busy one up to about 50 KB.

## Page build times

Pages are built in under 80 ms (measured on a Core2), except Apps, which can take about 87. A page that takes more than 80 ms prints
`ui: page N took M ms to build` over USB, so a regression shows up the day it is made. The first version of Settings, Storage
and Files each took about a second, and the side lights stopped while they did: Arduino's `getSketchSize()` reads the
whole program back from flash to check it. The size is now read once for each build, kept in the device's settings,
and asked for at start-up. The SD card's folders are counted a few entries at a time from the main loop, and a screen
only ever reads the last complete count.

Most of that time goes on words. A label of 13 letters took 960 µs to make, and now takes 290: LVGL looked for every letter in a table
of Arabic ones, and kept a list on the display that every other label had to search. `firmware/tools/fast_labels.py` changes both in
the copy that is downloaded, and `box()` and `label()` no longer put on the library's look only to take it off again. Opening a page,
before and after, on the same device:

| Page | Before | After |
|---|---|---|
| Settings | 219 ms | 150 ms |
| Calculator | 189 ms | 149 ms |
| Files | 144 ms | 116 ms |
| Computer | 136 ms | 118 ms |
| Inbox | 56 ms | 49 ms |

A few milliseconds come and go with any change to the program, also one that does not touch the page: Settings opened in 151 ms before
the owl was made quicker to draw and in 158 after. We think it is where the code lands in the chip's cache, and have not proven it.

## Drawing the owl

The owl on Home moves up to 30 times a second, so its frame is what the processor draws most. Three things were done for nothing:

- The dots of its right half were drawn one by one. They are now stamped into one mask, as the headline's are (`ui/kit/dots.h`).
- The screen is drawn in strips of 24 rows, and LVGL prepared every shape for each strip, also where it does not reach. `shape()`,
  `stroke()` and `triangle()` leave those out.
- What lies under the side lights is kept with every strip, pixel by pixel. It is now copied a run at a time: 1.0 ms for a screen
  and not 4.3.

| | Before | After |
|---|---|---|
| A frame of the owl on Home | 12 ms | 8 ms |
| Home, all of it | 78 ms | 71 ms |
| The Owly page, all of it | 64 ms | 53 ms |

What is left of Home is spread thin. The largest parts are filling shapes (9 ms) and reading the wallpaper from the slow memory
(7 ms, as fast as that memory goes).

## What reaches the screen

Drawing goes to a small buffer and then down a wire to the panel. The wire takes about 31 ms for a full screen, and it cannot
go faster: at the next speed up, 80 MHz, the panel gets almost every pixel wrong (`bustest 80`). So Owly remembers a number
for each row it has sent (`core/look/sent_rows.cpp`) and leaves out the rows that come out the same. A change that redraws a page
used to send all 240 rows; on most pages it now sends only the ones that changed.

| Redrawing a page after a change | Sending every row | Sending what changed |
|---|---|---|
| Inbox | 61 ms | 39 ms |
| Playing | 64 ms | 46 ms |
| To-do | 64 ms | 45 ms |
| Weather | 64 ms | 46 ms |
| Settings | 155 ms | 149 ms |

Settings hardly gains, because its time goes on building the page. The small pieces a page is made of come from a pool
(`core/small_blocks.cpp`) and not the system's allocator, which takes 6% off opening a page, measured with the pool on and
off in one build. It uses 256 KB of external RAM.

Sending is only the last step. Pages used to be built and drawn again on any news, which took far longer than sending them. A page
now changes only the words that differ, and is built again only when its layout changes:

| News on the Agents page | Built again | Changed in place |
|---|---|---|
| The list, a new step | 221 ms | 14 ms |
| The list, nothing new to see | 219 ms | 5 ms |
| One session, a new step | 335 ms | 80 ms |
| One session, nothing new to see | 289 ms | 6 ms |

These are the middle of 3 to 9 updates on a Core2, with three made-up sessions (`trace on` prints the cost of every update). A page
that is changed in place must look like one built from nothing: `test/emulator/test_updates.py` compares the two after random news.

The other pages that show news, at full speed and with the gentle battery saver, which runs the processor at a third of it:

| News | Built again | In place | Saver: built again | Saver: in place |
|---|---|---|---|---|
| Playing, a new song | 132 ms | 19 ms | 260 ms | 32 ms |
| Playing, nothing new to see | 132 ms | 1 ms | 260 ms | 6 ms |
| Home, a step of an agent | 110 ms | 6 ms | 236 ms | 10 ms |
| Home, a new song | 110 ms | 8 ms | 236 ms | 13 ms |
| Apps, news that is not on it | 100 ms | 1 ms | 189 ms | 1 ms |
| Inbox, the same | 92 ms | 1 ms | 295 ms | 1 ms |
| Weather, the same | 49 ms | 1 ms | 108 ms | 1 ms |
| Cards, the same | 96 ms | 2 ms | 217 ms | 3 ms |

What still builds the page again: a new message on Home or in the Inbox, and an agent that starts, stops or needs you.

Leaving out unchanged rows matters less now. Without it (`trace all`, on the gentle saver) a new message in the Inbox takes 323 ms
and not 289. What is changed in place, or moves on Home, takes the same either way, within a few milliseconds. It stays for the pages
that are built again, and costs 2 KB of memory.

`bench` prints the times in the first table. `panelcheck` reads the panel's own memory back and counts the pixels that are not what they should
be. After a page has come to rest the answer is 0, apart from a moving owl or a ticking clock.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
