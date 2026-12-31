<h1 align="center"><img src="../docs/images/brand/pages/docs-release.svg" alt="Before Owly is sold or published" width="100%"></h1>

## Must do

- [ ] Get legal advice on the licences before selling: the code is Apache-2.0, and the
      Arduino-ESP32 core (LGPL-2.1) carries its own obligations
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

## The website and the install page

`.github/workflows/site.yml` publishes `docs/` together with the newest release, cut into pieces for the
[install page](https://vilaksh01.github.io/Owly-Bot/install/). It runs after a release and when `docs/` changes on `main`. It needs
**Settings > Pages > Source** set to **GitHub Actions**, once. Until then the page says where to get the files instead.

## Before every release

    make check     # and look at CI: it fuzzes the firmware and compares its pages in the emulator
    make record    # the real thing, over USB, on the commit you tag. It takes about four and a half hours

Stop the bridge for the second one. It runs the tests that press the device (`make device` runs only those), restarts it 20 times and
then uses it for four hours, and writes what it found to [records](records/): the build, how fast it starts, the memory
at the beginning and the end, and what was not tried. Commit that file, also when something failed.

## Refreshing a release

If the files on a release are out of date and the version number has not changed, move the tag to the newer commit and push
it again. The release workflow builds from that commit and replaces the files and the text of the existing release:

    git tag -f -a v1.1.0 -m "Owly 1.1.0" && git push -f origin v1.1.0

Only do this before people depend on the files. After that, change the version.

## Signed updates

The release workflow signs `firmware.bin` (ECDSA P-256 over SHA-256, 72 bytes on the end of the file) and an official release refuses an
update without a good signature. The private key is the secret `OWLY_SIGNING_KEY` in the repository's `release` environment, which only
builds of a `v*` tag can read. Keep a copy somewhere safe and offline: without it no new update can be installed over Wi-Fi, only
over USB. If it leaks, publish a release with a new key in `core/update/release_key.h`, signed with the old one, and say so.

    python3 tools/sign_firmware.py --check firmware.bin    # is this file really signed?

`sealcheck` over USB asks a device to try a right, a forged and a changed signature.

The bridge is signed with the same key: `owly.py.signed` has the time of its commit and its checksum, and a bridge installs only a
later one. So a release has to be tagged on a commit that is newer than the last, or the bridges in use stay as they are. The key is
also in `bridge/owly_bridge/update.py`, and a test compares the two.

A fork that publishes its own releases makes its own key, puts the public half in `core/update/release_key.h` and `bridge/owly_bridge/update.py`, and signs with the same tool:

    openssl ecparam -name prime256v1 -genkey -noout -out key.pem
    OWLY_SIGNING_KEY=key.pem python3 tools/sign_firmware.py --public

## Check a download

Settings > About > Build says **Official release** for a build made by this repository's own release workflow, and
**Community build** for anything you built yourself. Each release has SHA-256 checksums and a
build attestation made by GitHub, so you can check that a file is the one that was published:

    gh attestation verify owly-core2-full.bin --repo vilaksh01/Owly-Bot
    sha256sum -c images.sha256

A port built with another toolchain says **Community build** and an unknown commit. The creator's credit lives in the
parts every board shares (`core/version.h`, the Credits and Build rows in `apps/settings.cpp`, the web page, the bridge,
`NOTICE` and the file headers), so a port brings it along without extra work.

## Keeping a record

The commit history is the record of who did what. Signing commits (`git config commit.gpgsign true`) makes it stronger.
`CITATION.cff` makes GitHub show "Cite this repository", and a release archived with Zenodo gets a DOI.

## Tested on the development unit (Core2 for AWS, iPhone and Mac)

First-run setup, factory reset and restoring from it, the web page and every call it makes,
updating from the web page, a broken update returning to the old version, every screen in five
looks against the layout audit, the Expenses flow, and a random-tap run.

## Not yet tested

- Android, Windows and Linux with a real Owly. CI runs the Windows installer from start to end, without one
- A real incoming and outgoing call
- The power button, and battery percentage off the cable
- One unexplained freeze was seen during development; `/owly/crashes.txt` records any repeat

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
