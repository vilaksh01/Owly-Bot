# 2. People's apps are Lua, with hot reload

**Status:** accepted

**Context.** We want a child and a professional to make something in minutes, without a toolchain, and without being able to
brick the device or reach what they should not.

**Decision.** Apps and scripts are Lua, run in a sandbox with no way to load code or reach the firmware's memory, and
leave with the Back gesture. They are edited in a browser or an editor and restart shortly after each save; a mistake
shows its line while the last good version keeps running.

**Consequences.** Anyone can write an app; a bad one cannot take the device down. The calls are a stable interface and
grow only by addition. The cost is speed, which is enough for a 320 x 240 screen.
