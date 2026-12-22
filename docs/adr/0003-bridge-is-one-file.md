# 3. The computer side is one Python file

**Status:** accepted

**Context.** The bridge must install on Windows, Mac and Linux from a link, and must match the firmware that hands it out.
A package of several files, or a choice of versions, is a way to get out of step.

**Decision.** `bridge/owly.py` is one file with the standard library plus `bleak` and `pyserial`. Owly's web page serves
it, the release carries it with a checksum, and `bridge/pyproject.toml` packages the same file for people who prefer a package manager.

**Consequences.** One version everywhere and a trivial install. The cost is a long file, which is why its logic is pure
functions tested without a device, and why splitting it needs a build step that joins it back up.
