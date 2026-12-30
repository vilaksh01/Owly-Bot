<h1 align="center"><img src="../docs/images/brand/pages/docs-porting.svg" alt="Porting Owly to another board" width="100%"></h1>

The layout of this guide (contract first, then a bring-up order) follows the idea behind
[QuotaFrame's porting guide](https://github.com/eMUQI/QuotaFrame/blob/main/docs/PORTING.md).

[HARDWARE.md](HARDWARE.md) says what each part of the Core2 does for Owly. This page is about other boards.

## What a board needs

| Required | Why |
| --- | --- |
| ESP32 or ESP32-S3 with at least 4 MB of PSRAM | Screen buffers, Bluetooth and apps live there |
| Room for two app slots of 4 MB or more (16 MB flash as shipped) | Safe updates with rollback |
| 320 x 240 landscape display with capacitive touch, supported by M5Unified | Every screen is laid out for this size |

Optional, each can be missing: side LEDs, vibration, speaker, microphone, SD card (no apps,
files or voice notes without it), motion sensor, clock chip.

## Status

| Board | State |
| --- | --- |
| M5Stack Core2 for AWS | Used for development |
| Core2 v1.0 / v1.3 | Expected to work, not tried |
| Core2 v1.1 (different power chip) | Power-off handled, not tried |
| CoreS3 and other ESP32-S3 boards | Not built yet |
| Other screen sizes | Not supported: layouts would need reworking |

## Where the hardware is touched

Only in `src/hal/`. The rest of the firmware asks it through these headers, which name no chip:

| Header | What it gives |
| --- | --- |
| `board.h` | Starting the board, LED pin and count, processor speed, cutting the power. **Start here.** |
| `panel.h` | Sending pixels to the screen, reading them back, brightness, sleep |
| `canvas.h` | Shapes, fonts and pictures drawn into memory, by M5GFX. It does not know the board, so a port can keep it |
| `input.h` | Fingers, the three circles, the power button, the motion sensor |
| `clock.h` | The clock chip |
| `card.h` | The drive for files. Without a card slot, give `storeBegin()` another file system, such as the flash inside |
| `power.h`, `gauge.h` | Battery and cable |
| `fx.h`, `lamps.h`, `owl_voice.h` | Speaker, vibration, LEDs |
| `recorder.h`, `beat.h` | Microphone (on Core2 it shares a pin with the speaker) |
| `ota.h`, `volumes.h` | Updates, and what fills the storage |

`tools/check.py` fails when a file outside `hal/` names M5Unified, a driver or a pin. The radios are in `net/`, and saved settings
use the ESP32's own storage: both stay as they are on another ESP32 board. The emulator is a small port of its own:
`sim/hardware.cpp` answers for part of `hal/`, and is a short example.

## Bring-up order

1. Add an environment to `platformio.ini`. `tools/slim_iram.py` and the PSRAM cache flag are for
   the original ESP32 only.
2. Display and touch. The USB command `shot` sends back what is on screen.
3. Navigation. A board without the three circles answers "no" in `input.cpp`, and needs keys on the screen instead.
4. Bluetooth: pair an iPhone and a computer, then check notifications and media keys.
5. Battery, sleep and power-off.
6. SD card, card apps and the web page.
7. Updates: install one over Wi-Fi, then install a version that crashes on purpose and check
   that the previous one comes back.
8. The optional hardware.

Tell us which steps you checked on a real device. We only call a board supported once it has been
tried on one.

## Without porting the firmware

You can also use the [protocol](PROTOCOL.md) to connect your own device to the Owly bridge, or to
control an Owly from your own program.

## Credit

A port is a new `hal/` and a new pin table, nothing else, so the credit screens come along on their own. Add
your name beside the others. See [CONTRIBUTING.md](../CONTRIBUTING.md#credit).

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
