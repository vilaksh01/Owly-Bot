# Ideas for your Owly

Here are some projects you could try. If you make one, we would like to see it.

## Write your first program

You can do this from a web browser, without installing or building anything.

1. On Owly, open **Wi-Fi** and join your network, or create a hotspot.
2. Scan the code with a laptop or tablet and enter the PIN.
3. Open **Scripts**, press **+ App** and give your app a name.
4. Press **Run**. You should see a green dot on Owly.
5. Keep **Live** ticked, change `40` to `90`, and stop typing. The dot changes on Owly.

If you make a mistake, Owly shows you which line it is on. Once you fix it, your program runs
again. Programs are saved on the memory card, so you have plenty of room.

If you prefer VS Code, Cursor or another editor, start the
[bridge](USER_GUIDE.md#the-bridge-mac-windows-linux) and run
`python3 bridge/owly.py watch ball.lua`. Owly runs your file every time you save it.

## Small projects

Each of these takes only a few lines of Lua. The commands are listed in the
[user guide](USER_GUIDE.md#scripts-and-apps).

| Project | Commands to use |
|---|---|
| A dice you roll by shaking | `owly.tilt()`, `owly.text()` |
| A catch the dot game | `owly.touch()`, `owly.disc()` |
| A spirit level | `owly.tilt()`, `owly.line()` |
| A coloured mood lamp | `owly.light()`, `owly.tapped()` |
| A desk doorbell | `owly.tone()`, `owly.show()` |
| Today's weather | `owly.online()`, `owly.get()` |

## Change how Owly looks

For these you need to build the firmware once, as described in the
[quick start](../README.md#quick-start).

- **A new theme.** Add a line to the table in `firmware/src/ui/ui_kit.cpp`.
- **A new mood.** Name it in `firmware/src/core/owl_mind.h` and draw it in
  `firmware/src/ui/owl_face.cpp`.
- **A new voice.** The hoots are described in `firmware/src/hal/owl_voice.cpp`.
- **A new wallpaper.** Put a picture in `firmware/assets/walls`.
- **A new item for the owl to wear.** See `firmware/src/core/pet_rules.h` and `drawWear` in
  `firmware/src/ui/ui_kit.cpp`.

## Give your owl a body

Nobody has built these yet.

- **Legs or a turning head.** A small servo board on the Grove port (I2C) is the easiest way. It
  needs a driver in `firmware/src/hal/`, because Lua programs cannot use the pins yet.
- **Wheels**, so your owl can come to you when an agent is waiting.
- **A stand, case or pendant** that you can 3D print.

## Try another board

To run Owly on a newer M5Stack, another brand or your own board, read the
[porting guide](PORTING.md). The hardware code is mostly in `firmware/src/hal/`.
