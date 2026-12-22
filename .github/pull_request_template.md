**What changes, and why** (one idea per pull request)

**Tried on** (board, computer, phone). "Only on my computer, no device" is a fine answer.

**Proof** (a test, a picture of the screen, a number)

- [ ] `make check` passes (or `python3 tools/check.py --quick` if I did not touch the firmware)
- [ ] There is a test, and it fails without the change
- [ ] Screens I changed pass `audit` in a dark theme and on e-paper, and build in under 80 ms
- [ ] New words have their nine translations (or an issue asking for them)
- [ ] If it changes the protocol, the bridge's commands, the files on the card or saved settings: it only adds, and the changelog says so
- [ ] No keys, passwords or personal paths
- [ ] My name is in `CONTRIBUTORS.md`, and `-- by:` is on any app I made

See the [engineering handbook](../docs/ENGINEERING.md) for what a review looks for.
