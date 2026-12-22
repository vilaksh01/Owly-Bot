# 5. An open protocol of JSON lines, only ever added to

**Status:** accepted

**Context.** Anything should be able to talk to Owly: a shell script, a build, another board. And whatever we ship will be
depended on, exactly as it behaves (Hyrum's law).

**Decision.** Messages are one JSON object per line over a Bluetooth UART service or USB, under 6000 bytes, documented in
`docs/PROTOCOL.md`. New fields are optional, a receiver ignores what it does not know, and a message is never given a new meaning.

**Consequences.** Old bridges keep working with new firmware and the reverse. The cost is carrying a few fields we would name
differently today.
