# 8. Every word on screen goes through one translation table

**Status:** accepted

**Context.** Hard-coded English cannot be translated, and scattered translations go stale.

**Decision.** Every string on screen is a key in `core/lang.cpp` with nine translations, in platform wording. The fonts for the
three Asian languages are built from the table, so `tools/check.py` fails when a word has a letter with no picture. Numbers
and addresses are fitted, not translated.

**Consequences.** Ten languages work everywhere and a missing word is caught. The cost is that adding a string means adding nine
translations, and a name typed in a script whose letters are not in the fonts shows as a box on the screen (the QR code
still carries it).
