<h1 align="center"><img src="../docs/images/brand/pages/docs-troubleshooting.svg" alt="When something does not work" width="100%"></h1>

Something not working? Don't worry. Run this first. It looks over your setup and tells you what to fix.

    python3 bridge/owly.py doctor

If that doesn't sort it out, find your problem below.

| What you see | Try |
|---|---|
| **Agents is empty** | The bridge is not running: `owly.py run` (or `owly.py autostart` so it starts when you sign in). Hooks fail silently when it is down, and Claude's status line says "Owly off" |
| **"One step left" on Agents** | A computer is connected but has no bridge. Install it once: [Install](USER_GUIDE.md#the-bridge-mac-windows-linux) |
| **The computer will not connect** | Forget Owly in the computer's Bluetooth list and pair again; on Owly, Settings > Bluetooth shows what is paired. Only one program should hold the link: stop a second bridge |
| **Windows does not offer to pair** | Open **Pair a device** on Owly first; the pop-up appears while it is open |
| **Hooks missing** | `owly.py install claude` (it keeps a backup of your settings) |
| **A key types the wrong thing** (an `@` in an editor) | Keys follow the app in front: check `~/.owly/actions.json`, the `when` rules in [Automation](AUTOMATION.md) |
| **Keys do nothing on a Mac** | Allow your terminal in System Settings > Privacy & Security > Accessibility and Automation |
| **Shuffle or repeat is missing** | The player did not offer it. An iPhone lists what each app takes; Apple Music does, some others do not |
| **No weather** | Choose a place: web page, or `owly.py place CITY`. It needs the bridge or the open web page for the reading |
| **`place --here` says it cannot tell** | Mac: run `~/.owly/owly-where` once in Terminal and choose Allow (needs the Xcode command line tools). Windows: turn Location on. Linux: install GeoClue. Or say a city |
| **A screenshot says "No screenshot"** | There is no card, or it is full or stopped answering; Owly tries three times before it gives up |
| **"Not enough memory" when starting Wi-Fi** | Restart Owly, then turn Wi-Fi on first |
| **The screen is frozen after an update** | It takes a minute or two; do not unplug it |
| **Everything is odd** | Settings > About > Factory reset starts again as new (the card is left alone unless you say so) |

Still stuck? Open an issue with the **Bug** template and paste what `owly.py doctor` prints.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
