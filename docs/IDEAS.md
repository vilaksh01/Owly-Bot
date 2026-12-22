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

## Imagine

Bigger things that people have asked for, with where each one begins, are in the
[long view of the roadmap](ROADMAP.md#the-long-view): programming for children with blocks, robots, a body with
legs and hands, add-in modules, other boards, small ML and AI models, and a collection of Owlys working together.

## Planned

These are not built. Each one says what it needs, so you can pick one up.

| Idea | What it needs |
|---|---|
| **A simulator in the browser**, so anyone can try every screen, app and pretend agent without a device. | The screens and apps built for a computer with stand-ins for the board. [Plan](SIMULATOR.md). |
| **Hindi, Tamil, Bengali and Thai.** | LVGL does not join these letters. Shape Owly's fixed words on a computer into the font ahead of time; show a placeholder for text from a phone. [Languages](LANGUAGES.md). |
| **Music lights that follow headphone music from a computer.** | The microphone cannot hear headphones. The bridge could listen to the computer's own sound output instead and send the beats: Linux (PulseAudio or PipeWire monitor, nothing to install), Windows (loopback capture, one pip package) and Mac (a free virtual audio device such as BlackHole; macOS has no other way). An iPhone's sound is not available to Owly or to anything else, so with headphones its lights keep the groove. |
| **Album art on the player.** | An iPhone's Bluetooth media service has no pictures, only the title, artist and times, so there is nothing to pull. A computer running the bridge could send a small picture of the cover (the bridge makes it 64 by 64 and Owly draws it in the record). Looking up covers on the internet by title would also work, but it sends what you listen to to a service, so it would need your say-so. |
| **Android's pairing pop-up (Fast Pair).** | Needs a model ID registered with Google, and Google's private key for it kept secret inside the firmware. An open firmware cannot keep it, so this is only for a maker who ships their own build. Windows already gets its pop-up (Swift Pair) while **Pair a device** is open. |
| **Apple's AirPods pop-up.** | Apple licenses it to hardware it certifies, and Owly neither can nor should imitate it. iPhone already shows Owly's battery through the standard battery service. |
| **Voice notes to anywhere.** Transcribe with Whisper on your computer or phone, then send the text to a notes app or another device. | A way for the bridge to fetch a recording (the web page can already download them over Wi-Fi), and a folder of small scripts on the computer that run for each new note. Whisper is too big for Owly itself. |
| **Other agents.** Grok, Muse and agents you write. | Any program can already report itself with `owly.py send` or `owly.py wrap` (see the [user guide](USER_GUIDE.md#agents)). A first-class entry needs only that agent's hooks, or its log, to read from. |
| **Groups you make yourself.** Drag one app onto another to make a group, and drag it out again. | The groups on the Apps screen are fixed today. Moving to a saved list on the card, and a long press to start dragging. |
| **More languages.** | Every word on screen goes through one table first. Latin scripts (Spanish, French, German, Portuguese, Indonesian, Filipino, Turkish and others) work with the fonts Owly has. Chinese needs a large font, Korean and Hindi need fonts and, for Hindi, text shaping that Owly does not have. |
| **A pet that needs you.** Hunger, thirst, play and sleep, petting on the screen, a sound that startles it. | Rules in `core/owl_mind.h` and `core/pet_rules.h`, which are plain C++ and tested on a computer. |
| **A second processor.** A board such as the Arduino Portenta H7 for vision or speech models, so that the owl's eyes could follow your face. | A serial link on the Grove port that speaks the same JSON lines as USB, and a small program on the other board. |
| **A Muse headband**, or other Bluetooth sensors, as a source of calm or focus. | Owly would be the Bluetooth client. It is a peripheral to computers today, so this needs a tested change in `net/ble.cpp`. |

## Try another board

To run Owly on a newer M5Stack, another brand or your own board, read the
[porting guide](PORTING.md). The hardware code is mostly in `firmware/src/hal/`.
