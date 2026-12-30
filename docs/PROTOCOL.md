<h1 align="center"><img src="../docs/images/brand/pages/docs-protocol.svg" alt="Owly message protocol" width="100%"></h1>
| `{"cmd":"halt","sid":"1"}` | Stop that session at its next step |
| `{"cmd":"steer","sid":"1","text":"Run the tests"}` | Hand that session a message |

## Link

Bluetooth LE, Nordic UART service:

| | UUID |
| --- | --- |
| Service | `6e400001-b5a3-f393-e0a9-e50e24dcca9e` |
| Computer writes | `6e400002-b5a3-f393-e0a9-e50e24dcca9e` |
| Device notifies | `6e400003-b5a3-f393-e0a9-e50e24dcca9e` |

Both characteristics need an encrypted, authenticated, bonded link: the device shows a six-digit
passkey. Messages are one JSON object per line, ended by `\n`. The same lines are accepted over
USB serial at 115200 baud, which is handy for testing.

Each line must be shorter than 6000 bytes, or the device ignores it. Send text as plain UTF-8,
because `\u` escapes can make it several times longer.

Over USB the device also takes plain-text test commands. `help` lists them all. Among them: `texts` (every word on screen and where it
is), `audit` (cut off or overlapping text), `shot` (a screenshot), `touch X Y`, `press X Y MS`,
`look APPEARANCE COLOUR` (try a theme without saving it), `demo` (your own content off the screen
until a restart), `welcome` (setup again), `friend NAME WAVES` (as if that Owly were heard), `wear N` (try something on), `meet 0|1`, `friends forget`, `owl N`, `owl lift`, `owl shake`, `name TEXT` (name the computer in use;
empty forgets it) and `who`.

## Web page calls

Anything on the same network can call the same endpoints with the PIN, so a script, Home Assistant or
a shortcut on your phone can talk to Owly without the bridge. For example
`curl -H "X-Pin: 123456" -d "title=Build&body=passed" http://owly-60a0.local/api/message` puts a message in the inbox,
`/api/place` (`name`, `lat`, `lon`, or `off=1`) and `/api/weather` (`t`, `code`, `day`, `hi`, `lo`, `rain`, `wind`) set the
place and its reading, and `/api/shot` takes a screenshot. The full list is in `services/web.cpp`.

The page Owly serves uses these, with the PIN in an `X-Pin` header: `/api/scripts`, `/api/script`
(read with GET, save with POST; the reply is `ok` or the mistake found), `/api/run`, `/api/stop`,
`/api/startup` and `/api/log`. Add `app=1` for full screen apps.

## Between Owlys

When meeting is turned on, each Owly sends a second advertisement for 0.4 s in every 2 s and listens
for 2.5 s in every 15 s. It is one 128-bit service UUID that carries, in order: `OWL`, the colour
theme and a count of waves (4 bits each), a number for the unit, what the owl wears, and its name
(10 bytes, ASCII, zero padded). See
`core/owl/friend_card.h`.

## Computer to device

| Message | Meaning |
| --- | --- |
| `{"cmd":"hello","host":"work-pc","os":"windows"}` | Introduce yourself; send first |
| `{"cmd":"game","name":"Asphalt","object":0}` | The game in front, while Owly is a controller. `object` (0 wheel, 1 board, 2 bat, 3 cue, 4 runner, 5 plane) is optional |
| `{"time":[1785398400,19800]}` | UTC seconds and time zone offset (an iPhone's time wins) |
| `{"cmd":"note","app":"CI","title":"Build","body":"passed"}` | Message in the inbox |
| `{"cmd":"agent","agent":"claude","acct":"work","host":"pc","sid":"1","state":"waiting","msg":"api"}` | Agent status: `running`, `waiting`, `done`, `idle`, `gone`. Optional: `doing` (what it is doing now), `model`, `ctx` (percent of context used), `task`, `reply`, `todo` (`{"done","of","now"}`), `heard` (your stop or message was picked up), `ran` (seconds this piece of work has taken: sent when a session is told again after a reconnect) |
| `{"cmd":"usage","agent":"claude","acct":"work","h5":42,"d7":18,"h5in":3300,"d7in":86400}` | Percent used, and seconds until each limit resets. `host` alone says which computer is signed in (empty: no longer) |
| `{"cmd":"ask","id":"a1","agent":"claude","tool":"Bash","hint":"npm test"}` | Ask for approval |
| `{"cmd":"cancel","id":"a1"}` | It was answered elsewhere |
| `{"cmd":"np","title":"Song","artist":"Band","app":"Music","playing":true,"dur":200,"pos":12,"rep":0,"shuf":1}` | What is playing. `rep` (0 off, 1 one song, 2 all) and `shuf` (0 or 1) only if the player can say: Owly shows the buttons only then |
| `{"cmd":"actions","list":["Run"],"icons":["play"]}` | Up to 24 deck tiles |
| `{"cmd":"status"}` | Ask for name, battery and uptime |
| `{"cmd":"sync"}` | What tasks and notes are there? Answered by `sync` |
| `{"cmd":"md_get","name":"Idea.md"}` | Send a note. Answered by `md` |
| `{"cmd":"md_put","name":"Idea.md","text":"..."}` / `{"cmd":"md_del","name":"Idea.md"}` | Write or delete a note (4 KB at most). Answered by `md_ok` |
| `{"cmd":"tasks_put","list":[["Buy milk",0,1798189200]]}` | Replace the to-do list: text (63 bytes), done, reminder. At most 30. The reminder is wall-clock seconds since 1970 (0: none). Answered by `md_ok` named `tasks` |
| `{"cmd":"app","name":"ball.lua","part":0,"of":2,"text":"..."}` | A card app in parts, saved and run when the last arrives (24 KB at most). Only from a computer that said `hello`. Answered by `app_ok`, with `error` if it was not run |
| `{"cmd":"place","name":"London","lat":51.509,"lon":-0.126}` / `{"cmd":"place","off":true}` | Where you are, for the Weather app and its map. Never guessed: you choose it (`owly.py place CITY`, or the web page). Kept across restarts. Out of range or both zero is refused |
| `{"cmd":"weather","t":84,"code":3,"day":1,"hi":9,"lo":7,"rain":100,"wind":14}` | The reading for that place: `t` tenths of a degree Celsius, `code` the WMO weather code Open-Meteo reports, `hi` and `lo` today in whole degrees, `rain` chance in percent, `wind` km/h. Ignored with no place. Kept in memory only, so the screen says "No weather yet" after a restart until the next one |
| `{"cmd":"presence","idle":3}` | Seconds since this computer was last used. Keys and media follow the one in use |
| `{"cmd":"pc","host":"studio","cpu":42,"mem":61,"bat":80,"chg":1}` | How busy that computer has been since its last reading, how full its memory is, and its battery, in percent, every five seconds. `chg` is 1 on its charger. Without a battery it leaves out `bat` and `chg`. After 30 seconds without one Owly shows nothing |
| `{"cmd":"changes","sid":"1","files":3,"add":40,"del":2,"branch":"main","list":[["src/a.c","edit",40,2]],"flow":[["edit","Edited a.c","+40 -2","2m"]],"log":[["a1b2c3d","Fix the build","1h","main"]]}` | Answer to "what changed". `list` is what git sees. `flow` is the steps the session took, newest first, at most 14: `[kind, title, detail, how long ago]`, kind one of `ask`, `say`, `read`, `edit`, `run`, `search`, `web`, `helper`, `done`, `wait`. `log` is the last commits, at most 8: `[hash, subject, how long ago, branch or tag]`. `error` replaces the git fields outside a git project |
| `{"cmd":"did","sid":"1","what":"copy","host":"pc","problem":""}` | Answer to "copy" or "open"; an empty `problem` means done |

An `agent` message may also carry `proj`, the name of the project folder.

Icons: `ok stop mode play paste new copy undo save image list edit lock eye home keyboard`.

## Device to computer

| Message | Meaning |
| --- | --- |
| `{"cmd":"permission","id":"a1","decision":"once"}` | `once` or `deny` |
| `{"cmd":"busy","id":"a1"}` | Not answered here: use the computer's own prompt |
| `{"cmd":"action","name":"x0"}` | Run deck tile 0 (`lock` locks the screen) |
| `{"cmd":"text","text":"..."}` | Put this on the clipboard |
| `{"cmd":"seek","to":61.5}` | Move the player to this second |
| `{"cmd":"mode","what":"repeat"}` | Step `repeat` (off, all, one) or `shuffle` to its next setting. The next `np` says what it is now |
| `{"cmd":"play","on":true}` | Owly is a controller (or, with `false`, no longer): say which game is in front |
| `{"cmd":"dirty"}` | A task or note changed on the device: sync when convenient |
| `{"cmd":"sync","id":7,"card":9,"tasks":[["Buy milk",0,0]],"notes":[["Idea.md",3826002220]]}` | `id` changes if the to-do list was wiped, `card` with the card (0: none). A note's number is the FNV-1a hash of its bytes, `null` if it is too long to carry |
| `{"cmd":"md","name":"Idea.md","text":"..."}` / `{"cmd":"md_ok","name":"Idea.md","ok":true}` | Answers to `md_get`, and to a write or delete |
| `{"cmd":"changes","sid":"1"}` | What has this session read and changed? |
| `{"cmd":"copy","sid":"1"}` / `{"cmd":"open","sid":"1"}` | Copy its last reply / open its project on the computer |

**Treat the device as a remote control, not as an authority.** A computer should only ever run
actions it defined itself; the device sends a number, never a command.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
