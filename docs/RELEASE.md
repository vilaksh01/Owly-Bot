# Before Owly is sold or published

## Must do

- [ ] Sign firmware updates. Today they are protected only by the web page's PIN and a tap on
      the device, and the page is plain HTTP.
- [ ] Get legal advice on the licences before selling: the code is Apache-2.0, and Adafruit
      NeoPixel (LGPL-3) and the Arduino-ESP32 core (LGPL-2.1) carry their own obligations
      (see THIRD_PARTY_NOTICES.md). Attach that file, LICENSE and NOTICE to what you ship.
- [ ] Search the name "Owly": it is already in use, for example by a graphic-novel series.
- [ ] Agree resale or rebranding terms with M5Stack, and check which certification your finished
      product needs.
- [ ] Test on the board backers will actually receive (current Core2 is v1.1).
- [ ] Flash `owly-core2-full.bin` onto a blank unit and go through the user guide's first five
      minutes with someone who has not seen Owly.
- [ ] Try a unit with an exFAT card, and two units in one room.
- [ ] Try a second, known-good SD card. The one in the development unit stalls for seconds on
      writes (large web uploads fail, small files work), so the update-from-card path has only
      been tried with web uploads of up to 70 KB.

## Tested on the development unit (Core2 for AWS, iPhone and Mac)

First-run setup, factory reset and restoring from it, the web page and every call it makes,
updating from the web page, a broken update returning to the old version, every screen in five
looks against the layout audit, the Expenses flow, and a random-tap run.

## Not yet tested

- Android, Windows, Linux (including both installers)
- The Windows installer from the release address. The Mac and Linux one was run against the published
  v1.1.0 (download, checksum, install steps with a stand-in Python), and the Owly-hosted installers were
  used on a real computer. The Windows one has not been run from the release.
- A real incoming and outgoing call
- The power button, and battery percentage off the cable
- One unexplained freeze was seen during development; `/owly/crashes.txt` records any repeat
