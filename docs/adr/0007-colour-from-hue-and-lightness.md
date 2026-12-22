# 7. Colours are made from a hue at fixed steps, and measured

**Status:** accepted

**Context.** A list of hand-picked hex codes drifts: some palettes are dull, some do not read, and every new one is an argument.

**Decision.** A card's palette is a hue at fixed lightness and chroma steps in OKLCH (`core/colour.cpp`), in a light and a dark
tone, and the tests require 7:1 contrast for words on paper and 4.5:1 for marks. The screen's themes keep one accent and neutrals.

**Consequences.** Nine hues in two tones agree with each other and always read. A new palette is a hue, not an opinion. The cost is
that a colour we love but that fails the measure is not allowed.
