<h1 align="center"><img src="../docs/images/brand/pages/docs-automation.svg" alt="Automation" width="100%"></h1>

Ways to make something happen on Owly, and to make Owly make something happen. Nothing here needs an account.
Where we have not tried a path on a particular phone or system, it says so.

## Tell Owly something

| From | How |
|---|---|
| A shell script, cron, a build | `owly.py notify --app CI --title "Build" --body "passed"` puts a message in the inbox (the bridge must be running) |
| Any command line tool | `owly.py send --agent mytool --state waiting --msg "needs you"` shows it on Agents; `owly.py wrap --agent aider -- aider` does it for you |
| Anything on the same network | The web API with the PIN: `curl -H "X-Pin: 123456" -d "title=Build&body=passed" http://owly-60a0.local/api/message`. The page, a script, Home Assistant and a phone's automation app all use these calls ([PROTOCOL.md](PROTOCOL.md#web-page-calls)) |
| Your own program, over Bluetooth | The [message protocol](PROTOCOL.md): one JSON object per line on a Bluetooth UART service |
| A coding agent | Hooks ([the user guide](USER_GUIDE.md#agents)); `owly.py install claude` adds them and `owly.py doctor` checks them |

On a phone, an automation app can make the same web calls when Owly's Wi-Fi is on and the phone can reach it
(iOS Shortcuts "Get contents of URL", Android's HTTP Shortcuts or Tasker). This should work; we have not
tried it on every phone yet.

## Make something happen on your computer

A tile on Owly, or a call from a Lua app, can press keys, open an app or run a command, only ones that **you**
wrote in `~/.owly/actions.json`. Owly sends a number, never a command, so a stranger's Bluetooth cannot run
anything.

    { "label": "Deploy", "icon": "play", "run": ["sh", "-c", "cd ~/site && ./deploy.sh"] }
    { "label": "New chat", "icon": "new", "when": [
        { "app": "Code|Cursor", "keys": "mod+shift+esc" },
        { "app": "Terminal|iTerm", "type": "/clear" } ] }

The first run writes a starter file. `when` lets one key mean different things in an editor and a terminal.

## Make something happen from Owly, over Wi-Fi

A Lua app is a button, a screen and a web call:

```lua
-- by: you
-- icon: bell
while true do
  owly.cls(0x000000)
  owly.text(160, 100, "Tap to ring", 0xFFFFFF, 2, true)
  owly.flip()
  if owly.tapped() and owly.online() then
    owly.post("http://homeassistant.local:8123/api/webhook/doorbell", "{}")
    owly.tone(880, 120)
  end
end
```

`owly.get` and `owly.post` reach your home server or any webhook (HTTPS certificates are not checked, so keep
secrets out of them). `owly.action("name")`, `owly.media("play")` and `owly.clipboard(text)` go over Bluetooth to
the bridge on your computer.

## Check on things, and draw them

A script that polls a page and shows the result is a remote monitor in a dozen lines: fetch with `owly.get`,
draw with `owly.text` and `owly.box`, and ring with `owly.tone` when something is wrong. Keep it as an app in
`/owly/apps` and it appears with the others. The [seven sketches](learn/README.md) build up to it.

## Let an AI app play with Owly

Owly speaks [MCP](https://modelcontextprotocol.io), the plug that AI apps such as Claude use for gadgets and tools.
Connect it and you can say "put a bouncing ball on my owl" or "ask me on Owly before you delete anything".

In Claude Code:

    claude mcp add owly -- ~/.owly/bridge/venv/bin/python ~/.owly/bridge/owly.py mcp

Other apps ask for the same thing as a command (that Python) and its arguments (`owly.py`, then `mcp`). The bridge has
to be running.

| The AI can | What you see |
|---|---|
| `owl_notify` | A message on Owly |
| `owl_ask` | A yes or no question. It waits up to a minute for your tap |
| `owl_run_app` | A small app it has just written, running on Owly |

An app can do anything Owly can, including reaching the web and, through the bridge, your computer's clipboard. So read
what your AI app is about to send before you allow it. Its apps are named `mcp-something`, and never replace yours.

## Make Owly a gadget of your Muse

Meta's [Muse](https://github.com/meta/muse-gadget-sdk) can use gadgets you build. `owly.py muse` makes Owly one of yours, with
Meta's own open source client. Then you can ask Muse to "tell me on Owly when it's done" or "ask me on Owly first".

You need a Linux computer with Bluetooth, such as a Raspberry Pi, with Owly's bridge running on it, and an SDK token of
your own from [gadgets.muse.ai](https://gadgets.muse.ai/settings/sdk-tokens). Read the
[terms](https://gadgets.muse.ai/sdk-terms) first. The token is yours alone: never share it, or put it in a repository or an app.

    sudo apt install bluez git python3-venv python3-dbus python3-gi python3-cryptography
    python3 -m venv --system-site-packages ~/.owly/muse-venv
    ~/.owly/muse-venv/bin/pip install "musegadget @ git+https://github.com/meta/muse-gadget-sdk@e03fbcc2bd1b9a9c32e4a384c6c0f285d2f0a1e3#subdirectory=linux"
    ~/.owly/muse-venv/bin/python ~/.owly/bridge/owly.py muse --token

It asks for the token, then opens pairing for the Muse app. After that, `owly.py muse` with the same Python connects again.

Muse gets the three things in the table above, as `owly.notify`, `owly.ask` and `owly.run_app`. It cannot run commands or
read files on the computer, which Meta's own installer would allow. Each app it writes waits for your yes on Owly. What Muse
sends goes through Meta's service, under its terms. Owly is not made or endorsed by Meta.

The commands were tested with Meta's client. Pairing with a Muse account has not been tried yet: tell us how it goes.

## Not built yet

Plugins for the bridge (a folder of Python files with hooks such as `on_agent` and `every(seconds)`), a
community app index, and block programming are on the [roadmap](ROADMAP.md).

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
