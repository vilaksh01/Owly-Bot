# 1. The firmware is layers, with logic in a core that needs no hardware

**Status:** accepted

**Context.** A device with a screen, three radios and a card is easy to tangle: a button handler reaches into the radio,
the radio into the screen. Tangled code cannot be tested without the device, and the device restarts whenever it is used for a test.

**Decision.** `core/` holds state, rules and text with no screen and no radio; `hal/` holds the board; `net/`, `services/`,
`ui/`, `apps/` and `script/` build on them, each allowed to use only the layers below it. `tools/check.py` enforces it, with a
list of known exceptions that may only get shorter. Anything that can be decided without hardware is decided in `core/`
and tested on a computer.

**Consequences.** Most of the logic (cards, colour, text fitting, the owl, translations, the PNG writer) has a test that runs in
seconds with sanitizers. A port changes `hal/` and a pin table. The cost is some indirection, and a handful of old exceptions
still to remove.
