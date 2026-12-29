# Other people's work in Owly

Owly's own code is Apache-2.0. These keep their own licences.

## In the firmware

| What | Version | Licence | From |
|---|---|---|---|
| Arduino core for ESP32 (with ESP-IDF, Apache-2.0) | 2.0.17 | LGPL-2.1 | <https://github.com/espressif/arduino-esp32> |
| Adafruit NeoPixel | 1.16.0 | LGPL-3.0 | <https://github.com/adafruit/Adafruit_NeoPixel> |
| NimBLE-Arduino (see its NOTICE) | 2.6.0 | Apache-2.0 | <https://github.com/h2zero/NimBLE-Arduino> |
| LVGL (includes Nayuki's QR code generator, MIT) | 9.6.1 | MIT | <https://github.com/lvgl/lvgl> |
| M5Unified | 0.3.1 | MIT | <https://github.com/m5stack/M5Unified> |
| M5GFX (includes LovyanGFX, BSD) | 0.3.1 | MIT | <https://github.com/m5stack/M5GFX> |
| ArduinoJson | 7.4.3 | MIT | <https://github.com/bblanchon/ArduinoJson> |
| Lua, in `firmware/lib/lua` | 5.4.7 | MIT | <https://www.lua.org> |

## Fonts and pictures

| What | Licence |
|---|---|
| Montserrat (`firmware/src/ui/fonts`, and LVGL's) | SIL OFL 1.1, text in `firmware/src/ui/fonts/OFL.txt` |
| Source Han Sans (LVGL's Chinese font) | SIL OFL 1.1 |
| Noto Sans CJK (the Chinese, Japanese and Korean letters in `firmware/src/ui/fonts`, cut down by `tools/make_fonts.py`) | SIL OFL 1.1, text in `firmware/src/ui/fonts/OFL-Noto-CJK.txt` |
| DejaVu (Arabic, Persian and Hebrew; screensaver text) | DejaVu Fonts licence |
| Font Awesome Free symbols (LVGL's icons) | SIL OFL 1.1 (font), CC BY 4.0 (icons) |
| Noto Emoji pictures (`firmware/assets/emoji.bin`, from <https://github.com/googlefonts/noto-emoji>) | Apache-2.0 |
| UNSCII | Public domain |
| M5Stack Core2 for AWS case model (`firmware/sim/case.bin`, drawn by the emulator and shown in the renders in `docs/images/renders`; not part of the firmware) | MIT, Copyright (c) 2021 M5Stack, text in `firmware/sim/case-LICENSE.txt` |
| Wallpaper photographs (NASA) | Public domain in the US; see `firmware/assets/walls/CREDITS.md` |

## On the computer

The bridge installs `bleak` (MIT) and `pyserial` (BSD-3-Clause) with pip; they are not copied
into this project.

## On the website

| What | Version | Licence | From |
|---|---|---|---|
| ESP Web Tools, in `docs/install/vendor` (with the parts bundled in it) | 10.5.2 | Apache-2.0, text in `docs/install/vendor/LICENSE` | <https://github.com/esphome/esp-web-tools> |

## If you ship Owly in a product

The two LGPL libraries mean whoever receives your firmware must be able to rebuild it with their
own version of those libraries. Publishing your source and build files does that; a closed
product needs more care. This is a summary, not legal advice.
