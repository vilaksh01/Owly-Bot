<h1 align="center"><img src="../docs/images/brand/pages/docs-hardware.svg" alt="Hardware" width="100%"></h1>

Owly runs on an off-the-shelf M5Stack Core2. There is nothing to solder and no board of our own to make. This page says
what to buy, what each part of the board does for Owly, and what has and has not been tried.

## What you need

| | Needed | Notes |
|---|---|---|
| M5Stack Core2 | Yes | The firmware was built and tried on a Core2 for AWS. See [which Core2](#which-core2) |
| USB-C cable that carries data | Yes | Some cables only charge |
| microSD card, FAT32 | No, but recommended | Apps, notes, voice notes, files and screenshots live on it. Without a card Owly still runs |
| A computer | To flash it once | After that, Owly updates from its own web page. Agents, shortcuts and music titles need the [bridge](USER_GUIDE.md#the-bridge-mac-windows-linux) running on a Mac, Windows or Linux computer |
| An iPhone | No | Notifications and calls need one. Music and volume work with any phone |

## Which Core2

| Board | Power chip | Battery | Motion sensor | Status |
|---|---|---|---|---|
| Core2 for AWS | AXP192 | 500 mAh | MPU6886 | What Owly is developed on. M5Stack lists this kit as end of life; its successor is the [Core2 for AWS v1.3](https://docs.m5stack.com/en/core/Core2_For_AWS_v1.3) |
| Core2 v1.0 | AXP192 | 390 mAh | MPU6886 | Expected to work, not tried |
| [Core2 v1.1](https://docs.m5stack.com/en/products/sku/K010-V11) | AXP2101 | See M5Stack | See M5Stack | Power-off is handled for the different chip. Not tried |
| [Core2 v1.3](https://docs.m5stack.com/en/core/Core2_v1.3) | AXP192 | See M5Stack | BMI270 | Not tried |

The ten side lights are on the base of the Core2 for AWS. Other models have none, and Owly runs without them: set
`LED_COUNT` to 0 in `firmware/src/hal/board.h`. Anything that is not in the table is a port ([PORTING.md](PORTING.md)).

## What is on the board, and what Owly does with it

| Part | What Owly uses it for |
|---|---|
| ESP32-D0WDQ6-V3, two cores at 240 MHz, 520 KB RAM | Bluetooth to your phone and computer, Wi-Fi for the web page and updates |
| 16 MB flash and 8 MB PSRAM | Two app slots, so an update that fails goes back to the old version. The screen buffers and Lua apps use the PSRAM |
| 2.0 inch 320 x 240 screen (ILI9342C) with capacitive touch (FT6336U) | Every screen, and the three touch circles under it |
| Power chip (AXP192, or AXP2101 on v1.1) | Charging, the backlight, the vibration motor, 5 V for the side lights, and powering off |
| Battery | The charge shown, and an estimate of time left from the rated size in `board.h` |
| Speaker | The owl's hoots, chimes, alarms and tones |
| Microphone | Voice notes, and the lights following a beat. Off until you turn it on, and it keeps only a level. On the Core2 it shares a pin with the speaker, so Owly shuts the speaker before it listens |
| Vibration motor | Buzzes for messages and alerts |
| Motion sensor | The owl notices being lifted, shaken or turned over. Play mode steers with it, and Lua reads it with `owly.tilt()` |
| Real-time clock (BM8563) | Keeps the time through a restart |
| microSD slot | Read and written over SPI at 20 MHz, with the pins that M5Unified reports. Owly never formats a card |
| Ten addressable lights (the AWS base, pin 25) | Message and music effects |
| USB-C | Charging, flashing, and a serial console at 115200 baud for tests (`texts`, `shot`, `audit`) |
| ATECC608 secure element | Not used |
| Grove and bus connectors | Not used yet. Peripherals are on the [roadmap](ROADMAP.md) |

Pins come from M5Unified (`m5stack/M5Unified@0.3.1`), not from numbers in our code, except the lights. That is also why there is
nothing to wire.

## Flashing

You need a computer and the cable. Either build it, with [PlatformIO](https://platformio.org/install/cli):

    cd firmware && pio run -t upload       # about two minutes; the screen stays still

or flash the ready-made image from the releases page:

    python -m pip install esptool
    python -m esptool --chip esp32 write_flash 0x0 owly-core2-full.bin

Flashing a whole image erases saved settings and pairings. Use it for a new unit or to repair one. A working Owly updates from
its web page or from the memory card instead.

Your computer may need the driver for the board's USB serial chip. M5Stack's page for your model links it. Opening the serial
port restarts the board, which is why test tools say so before they start.

## Care

- The battery is lithium. If the case swells, stop using it. Do not charge it under a pillow or on soft furniture.
- Power Owly off from the screen (hold the side button for a second) before taking out the card, so a write in progress finishes.
- Keep it out of a hot car. The owl looks hot when the board gets warm, but a lithium battery ages faster in the heat anyway.

## Cases and stands

There are none in this repository yet. If you design one, add it under `hardware/` with the source (STEP, FreeCAD or
OpenSCAD), a print-ready STL, a photo of it printed with the board in it, the Core2 revision it fits, and its licence. CERN-OHL-P-2.0
and CC BY 4.0 suit designs. Then add a row to the table in [COMMUNITY.md](COMMUNITY.md#show-what-you-made).

## Not yet tried

Only one Core2 for AWS has run Owly, so every other row above is what the specifications say, not something we have seen. Two
things on that unit are worth knowing. Its SD card stalls for seconds on large writes (small files work, and the firmware
verifies and retries screenshots). Battery life off the cable has not been measured. [RELIABILITY.md](RELIABILITY.md) and
[RELEASE.md](RELEASE.md) list what is and is not proven. If you try another board, please
[say how it went](TESTING.md).

The specifications above are from M5Stack's own pages for the
[Core2 for AWS](https://docs.m5stack.com/en/core/Core2_For_AWS) and the revisions linked in the table.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
