# 6. The screen is drawn with flat colours and few objects

**Status:** accepted

**Context.** Blending, clipping masks and hundreds of objects are cheap on a phone and costly on a small processor: a
first version of the cards screen took long enough to stop the side lights.

**Decision.** Screens use flat fills with no alpha, no clipping masks and no shadows; a long list is grouped or searched
rather than drawn whole; an animation redraws its own corner. A page builds in under 80 ms, and the firmware prints any
that does not.

**Consequences.** Everything feels immediate, and regressions are visible the day they appear (this is how three pages that
took a second each were found). The cost is some visual restraint, which the design guidelines turn into a style.
