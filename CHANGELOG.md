<h1 align="center"><img src="docs/images/brand/pages/changelog.svg" alt="Changes" width="100%"></h1>

## 1.1.0

The first public version of Owly, a desk pet for the M5Stack Core2.

### Latest
- **Computer**: the last three minutes of your computer's processor, its memory and battery, and the plan limits closest to running
  out. The owl works along while the computer works hard, and is glad when a long piece of work is done. New message: `pc`
- Pages open faster, the ones with many words most: Settings in about 155 ms and not 219, the calculator in about 150 and not 189
- The owl takes a third less work to draw, and Home is redrawn in 71 ms and not 78
- The bridge keeps itself up to date: once a day it looks for a newer one that is signed by the project. `owly.py update` does it now,
  and `owly.py update --off` stops it. The bridges already in use have to be installed once more to get this
- Installing the bridge again puts the new one in place of the one that is running, on a Mac, Windows and Linux
- Computer also shows a connected computer whose bridge is too old to send its figures, and says so
- Switching off and restarting go straight to a dark screen, with no words after the slider
- The list you choose a Home app from scrolls, so it has room for more apps
- **Settings > Storage > Back up to the card**: your settings, lists, alarms, cards and your owl's life, to put back after a reset or on
  another Owly. Wi-Fi passwords and pairings stay out of it
- `make record` tests a release on a real Owly (every agent and script test, 20 starts, four hours of use) and writes down what it found
- The Meet Owlys screens are translated
- A mark on each limit shows how much of its time has passed, so you see whether you will run out before it resets
- The project's own tools have tests: each check is shown something wrong and has to find it. Fixed: the list of untranslated words
  left out most of `ui/`
- Fixed: on Windows `owly.py add` refused an app given as a file
- Codex's limits and tokens show on Owly like Claude's, with nothing to install, on a Mac, Windows and Linux
- The firmware's tests are a file for each part of the logic, each test has a name, and one can be run by itself. The battery gauge,
  the plan limits, approvals and adding apps have tests now, and `make coverage` keeps the tests from falling behind the code
- Fixed: a loud beat could put wrong colours in the ring of light round the screen
- Fixed: the calculator took a number of 32 digits or more for two numbers and multiplied them
- The services and the screen no longer depend on each other: the screen uses the services, never the other way. `check.py` reads the
  compiled files as well as the `#include` lines, so a call from a low layer to a high one is found however it is made
- `core/` and `ui/` are grouped by topic ([ARCHITECTURE.md](docs/ARCHITECTURE.md))
- Bluetooth is a file for each of its jobs (links, the iPhone, keys and pads, what is sent to everyone nearby), and so is the design
  system (shapes, icons, lists, dot type, the owl). Each was one file of more than a thousand lines
- Everything that touches the board is in one folder, `hal/`: the screen, touch, the circles, motion, the clock and the card too.
  `check.py` refuses it anywhere else, so moving Owly to another board means changing that folder
- `SECURITY.md` says what happens to a security report, and private reports are switched on
- The firmware's layers have no exceptions left. The screen's one file of 2,260 lines is now a dozen, the web page is apart from
  Wi-Fi. Fixed: the bridge could lose a request from Owly before it was done
- The computer side is a package of small modules, where it was one file of 3,400 lines. You still download one `owly.py`, less than
  half the size, and Claude Code waits half as long for each hook
- An installer that fails or is cut short leaves the bridge you had. Fixed: the Windows installer printed an error as it started
- Fixed: after a connection Owly could stop announcing itself, so a bridge that lost its link never found it again
- Messages made up by a program are given to the firmware for a minute on every change (`make fuzz`). Fixed: a computer that sent a
  song of an absurd length could upset the Music page
- What an iPhone sends is read by tested code, and no function of the firmware has more than 25 ways through it, which `check.py` holds to
- The keys of the script editor keep the same distance from the edge as everywhere else
- Windows: song names work with Python 3.13 and newer, and the installer no longer tries to build a package from source for them
- The tests are cases of Python's own `unittest`, and one command runs them. `check.py` runs its checks side by side
- The test commands typed over USB are a table in `console.cpp`, where they were one long `if`. `help` lists them. Messages from a
  computer each have a function of their own too. Fixed: `call on` now shows an answered call
- Every page that shows news changes only what differs. A new song on Playing takes 19 ms, where it took 132, and news that is not on
  the page 1 to 2 ms. On the Agents page a new step takes 14 to 80 ms, where it took 221 to 335
- Fixed: with battery saver on and **Lights with screen on** set to On, music put the side lights out and silence brought them back
- The touchpad goes by how fast your finger moves, so a swipe carries the pointer much further, and no movement is lost on a busy link
- Signed updates: an official release refuses an update that is not signed with the project's key. Your own builds still take any
- A ring of light round the screen: an agent working, a question, yes, no, news, your voice
- Approving lights the sides in green
- A colour and a new icon for every app, Lua apps too. `palette` joins the icons a script can ask for, and Sketch uses it
- Side lights that pulse smoothly in the theme's colours, follow the owl's mood and move with the ring on the screen
- Torch: the side lights in any colour and strength. Hold its key in the control panel to open it
- Battery savers turn off every light that is only for show, and dim the torch
- Apps as a cloud of bubbles to drag, throw and zoom. **Settings > Home screen > Apps** switches between it and the grid
- `owly.py muse`: Owly as a gadget of your own Muse, with your own token (Linux). It can message, ask and offer apps, and nothing else
- Install from the browser, on a page of its own. It sends the program four times as fast as the installer does by default
- Screens update faster: only the rows that changed are sent to the panel
- `panelcheck` over USB compares the panel with what should be on it
- A 3D view of the device in the emulator, and a stand-in microphone for trying the dancing
- A website and `llms.txt`
- `owly.py mcp`: AI apps can put messages, questions and their own little apps on Owly
- Guides rewritten in plain English, and page titles in Owly's own handwriting
- Play mode no longer restarts Owly or uses a second Bluetooth name. Forget Owly and pair it again once on each device
- Choose which computer or phone you control. The mouse is now a touchpad with a scroll strip, Left and Right
- The cue has a Pull button with power and spin
- The touchpad follows from the first pixel, goes further on a quick swipe and shows where your finger is
- Pick only what you are doing. Owly chooses mouse, game pad or swipes itself, and Keys mode is gone
- New `play` and `game` messages between Owly and the bridge
- Softer side lights on both Low and High

### Coding agents
- See every Claude Code session: working, waiting, finished, stopped
- Approve, deny, answer, steer or stop from the device
- Steps, changed files, commits and usage limits
- `owly.py doctor` finds and explains setup problems

### The owl
- 23 moods, a bedtime, and it misses you when you are away
- Feed it, dress it, level it up, meet other Owlys

### Phone and computer
- Notifications and calls from an iPhone (Android is planned)
- Music, volume, seek, shuffle and repeat
- Shortcut keys that follow the app in front
- Game pad or mouse in Play mode

### Every day
- Weather, clock, timers, focus, to-do, notes, voice notes
- Expenses, calculator, files, screenshots
- Cards: QR business cards and more, over forty templates

### Make it yours
- Lua apps with live reload, from the browser or your editor
- Web page for code, cards, files and updates
- Themes, wallpapers, screensavers, folders, ten languages

### Try it without the device
- Emulator: the real firmware on your computer, shown in a browser

### Fixed
- Swiping the shortcut keys no longer drags the tab bar
- Keys: pick which connected computer or phone they drive
- Limits: remove one account at a time
- Settings, Storage and Files open about ten times faster
- Demo mode no longer saves over your cards or place
- Calculator, Apps, Agents and To-do screens read more cleanly
