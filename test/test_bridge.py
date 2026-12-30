# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Checks of the bridge that need no device: python test/test_bridge.py"""
import asyncio, io, json, os, sys, tempfile, time
BRIDGE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "bridge")
sys.path.insert(0, BRIDGE)
import owly

sent_local = []
owly.to_daemon = lambda m, wait=0.0: sent_local.append(m)
class A: agent, account, wait, wrap = "claude", "work", 30, None
for event in ("UserPromptSubmit", "PreToolUse", "PostToolUse", "Stop"):
    sys.stdin = io.StringIO(json.dumps({"hook_event_name": event, "session_id": "abc", "cwd": "/x/core2",
                                        "tool_name": "Edit", "tool_input": {"file_path": "/x/core2/ui.cpp"}}))
    before = sys.stdout = io.StringIO()
    owly.run_hook(A)
    sys.stdout = sys.__stdout__
    assert before.getvalue() == "", "a hook printed something"
assert [m.get("doing") for m in sent_local] == ["Thinking", "Editing ui.cpp", None, None], sent_local
assert owly.activity("Bash", {"command": "/usr/bin/pio run"}) == "Running pio"

# MCP: an AI app finds three tools, and each reaches the bridge as an ordinary message
heard = []
was_up, was_send = owly.daemon_up, owly.to_daemon
owly.daemon_up = lambda: True
owly.to_daemon = lambda m, wait=0.0: heard.append(m) or {"decision": "once", "error": ""}
def rpc(method, **params):
    return owly.mcp_reply({"jsonrpc": "2.0", "id": 1, "method": method, "params": params})
assert rpc("initialize", protocolVersion="x")["result"]["protocolVersion"] == "x"
assert [t["name"] for t in rpc("tools/list")["result"]["tools"]] == ["owl_notify", "owl_ask", "owl_run_app"]
assert owly.mcp_reply({"jsonrpc": "2.0", "method": "notifications/initialized"}) is None
assert rpc("tools/call", name="owl_ask", arguments={"action": "deploy", "detail": "to test"})["result"]["content"][0]["text"] == "yes"
rpc("tools/call", name="owl_run_app", arguments={"name": "../../ga me", "code": "owly.flip()"})
rpc("tools/call", name="owl_notify", arguments={"title": "t" * 90, "body": "b"})
assert [m["cmd"] for m in heard] == ["ask", "app", "note"], heard
assert heard[1]["name"] == "mcp-game.lua" and len(heard[2]["title"]) == 40, heard
assert rpc("tools/call", name="owl_run_app", arguments={"name": "x", "code": " "})["result"]["isError"]

# Muse gets the same three and nothing else, and a program of its waits for a yes on Owly
muse = owly.MuseCommands()
assert sorted(muse.specs()) == ["owly.ask", "owly.notify", "owly.run_app"]
assert set(muse.specs()["owly.ask"]["required"]["action"]) == {"type", "description"}
for name in ("system.run", "file.read", "file.write", "owl_notify", ""):
    assert not muse.run(name, {"command": "id"})["ok"], name
heard.clear()
assert muse.run("owly.run_app", {"name": "ball", "code": "owly.flip()"}, 1000)["ok"]
assert [(m["cmd"], m.get("agent"), m.get("name")) for m in heard] == [("ask", "muse", None), ("app", None, "muse-ball.lua")], heard
owly.to_daemon = lambda m, wait=0.0: heard.append(m) or {"decision": "deny", "error": ""}
heard.clear()
assert not muse.run("owly.run_app", {"name": "ball", "code": "owly.flip()"})["ok"] and [m["cmd"] for m in heard] == ["ask"]
assert muse.run("owly.notify", {"title": "Hi", "body": "b"})["ok"] and heard[-1]["app"] == "Muse"
owly.daemon_up = lambda: False
assert rpc("tools/call", name="owl_notify", arguments={})["result"]["isError"]
assert rpc("nonsense")["error"]["code"] == -32601
owly.daemon_up, owly.to_daemon = was_up, was_send

async def daemon():
    wire = []
    d = owly.Daemon()
    async def raw(b): wire.append(json.loads(b))
    d.send_raw = raw
    await d.take_meta({"cmd": "meta", "sid": "abc", "model": "Opus", "ctx": 10})  # before the session
    assert wire == []
    d.memory["agent", "abc"] = (time.time(), {"cmd": "agent", "sid": "abc", "state": "running"})
    await d.take_meta({"cmd": "meta", "sid": "abc", "model": "Opus", "ctx": 10})  # unchanged: quiet
    assert wire == []
    await d.take_meta({"cmd": "meta", "sid": "abc", "model": "Opus", "ctx": 11})
    assert wire == [{"cmd": "agent", "sid": "abc", "state": "running", "model": "Opus", "ctx": 11}]
asyncio.run(daemon())

mac = '[{"provider":"claude","usage":{"primary":{"usedPercent":41.6,"resetsAt":"2099-01-01T00:00:00Z"},"secondary":{"usedPercent":130}}}]'
win = '{"provider":"codex","usage":{"primary":{"used_percent":5,"resets_at":"2000-01-01T00:00:00+00:00"},"secondary":{"used_percent":7,"isSyntheticPlaceholder":true}}}'
a, b = owly.codexbar_message(mac, "claude", "me"), owly.codexbar_message(win, "codex", "default")
assert (a["h5"], a["d7"]) == (42, 100) and a["h5in"] > 0 and "d7in" not in a, a
assert b == {"cmd": "usage", "agent": "codex", "acct": "default", "h5": 5, "h5in": 0}, b
for bad in ("", "nope", "[]", '{"error":"x"}', '[1,2]', '{"usage":null}', '{"usage":{"primary":3}}'):
    assert owly.codexbar_message(bad, "claude", "me") is None, bad
if os.name != "nt":  # the stand-in program is a shell script
    fake = os.path.join(tempfile.mkdtemp(), "fake-codexbar")
    open(fake, "w").write("#!/bin/sh\ncat <<'X'\n" + mac + "\nX\nexit 1\n")
    os.chmod(fake, 0o755)
    assert owly.codexbar_read(fake, "claude")["h5"] == 42
print("bridge checks passed")

# ---- accounts
import pathlib, tempfile
home = pathlib.Path(tempfile.mkdtemp())
def account(folder, path, email):
    folder.mkdir(exist_ok=True); path.write_text(json.dumps({"oauthAccount": {"emailAddress": email}}))
account(home / ".claude", home / ".claude.json", "sam@work.com")
account(home / ".claude-home", home / ".claude-home/.claude.json", "sam@home.net")
account(home / ".claude-side", home / ".claude-side/.claude.json", "pat@work.com")
(home / ".claude-empty").mkdir()
pathlib.Path.home = classmethod(lambda cls: home)
os.environ.pop("CLAUDE_CONFIG_DIR", None)
found = owly.claude_accounts()
assert [e for _, e in found] == ["sam@work.com", "sam@home.net", "pat@work.com"], found
assert owly.account_label("claude", None) == "sam@work"
os.environ["CLAUDE_CONFIG_DIR"] = str(home / ".claude-side")
assert owly.account_label("claude", None) == "pat"
os.environ.pop("CLAUDE_CONFIG_DIR")

# ---- what gets sent
assert owly.one_line("## Done\n- fixed `a.py`, see [this](http://x)", 80) == "Done fixed a.py , see this", owly.one_line("## Done\n- fixed `a.py`, see [this](http://x)", 80)
assert owly.todo_progress([{"status": "completed"}, {"status": "in_progress", "activeForm": "Testing"}]) == {"done": 1, "of": 2, "now": "Testing"}
assert owly.todo_progress(None) is None and owly.todo_progress([3]) is None

# ---- stop and steer, through a real socket, with the real hook code
async def control():
    wire = []
    d = owly.Daemon()
    async def raw(b): wire.append(json.loads(b))
    d.send_raw = raw
    server = await asyncio.start_server(d.local_client, "127.0.0.1", 47999)
    script = ("import sys,io,json; sys.path.insert(0," + repr(BRIDGE) + "); import owly;"
              "owly.PORT=47999;\nclass A: agent,account,wait='claude','t',30\nowly.run_hook(A)")
    async def hook(event, **data):
        payload = json.dumps({"hook_event_name": event, "session_id": "s1", "cwd": "/x/p", "tool_name": "Read",
                              "tool_input": {"file_path": "a"}, **data})
        p = await asyncio.create_subprocess_exec(sys.executable, "-c", script, stdin=-1, stdout=-1)
        out, _ = await p.communicate(payload.encode())
        await asyncio.sleep(0.1)
        return json.loads(out) if out.strip() else None
    assert await hook("UserPromptSubmit", prompt="fix the bug") is None and wire[-1]["task"] == "fix the bug"
    assert await hook("PreToolUse") is None
    d.received(b'{"cmd":"steer","sid":"s1","text":"Run the tests"}\n')
    assert await hook("PreToolUse") is None, "a message waits for a result"
    out = await hook("PostToolUse")
    assert "Run the tests" in out["hookSpecificOutput"]["additionalContext"] and wire[-1]["heard"]
    assert await hook("PostToolUse") is None, "handed over twice"
    d.received(b'{"cmd":"halt","sid":"s1"}\n')
    out = await hook("PreToolUse")
    assert out["continue"] is False and out["hookSpecificOutput"]["permissionDecision"] == "deny", out
    assert await hook("PreToolUse") is None
    d.received(b'{"cmd":"steer","sid":"s1","text":"Commit"}\n')
    out = await hook("Stop", last_assistant_message="**All** good")
    assert out["decision"] == "block" and wire[-1]["state"] == "running" and wire[-1]["reply"] == "All good", (out, wire[-1])
    assert await hook("Stop") is None and wire[-1]["state"] == "done"
    d.received(b'{"cmd":"halt","sid":"s1"}\n')
    await hook("UserPromptSubmit", prompt="next job")
    assert await hook("PreToolUse") is None, "a stale stop hit the next task"
    assert "want" not in json.dumps(wire) and '"folder"' not in json.dumps(wire)
    await d.announce_accounts()
    assert {"cmd": "usage", "agent": "claude", "acct": "pat", "host": owly.HOST, "tok": 0} in wire, wire[-3:]
    server.close()
asyncio.run(control())
print("account and control checks passed")

# ---- new: transcript, tokens, questions, tasks, keys
import datetime as dt
t = pathlib.Path(tempfile.mkdtemp())
(t / "projects/p").mkdir(parents=True)
def rec(mid, at, inp, out, side=False):
    return json.dumps({"timestamp": at.isoformat().replace("+00:00", "Z"), "isSidechain": side,
        "message": {"id": mid, "model": "claude-sonnet-5-5-20260101", "usage": {"input_tokens": inp, "output_tokens": out, "cache_read_input_tokens": 80000}}})
now = dt.datetime.now(dt.timezone.utc)
log = t / "projects/p/a.jsonl"
log.write_text("\n".join([rec("m0", now - dt.timedelta(hours=9), 999, 999), rec("m1", now, 1000, 500), rec("m1", now, 1000, 500), "junk", rec("m2", now, 2000, 0)]) + "\n")
meter = owly.TokenMeter()
assert meter.total(t) == 3500, meter.total(t)
with open(log, "a") as f: f.write(rec("m3", now, 100, 0) + "\n" + '{"half')
assert meter.total(t) == 3600 and meter.total(t) == 3600
assert owly.context_of(log) == {"model": "Sonnet 5.5", "ctxk": 80}, owly.context_of(log)
assert owly.context_of("/nonexistent") == {} and owly.context_of(None) == {}
assert owly.model_name("claude-opus-5-5") == "Opus 5.5" and owly.model_name("claude-fable-5-2") == "Fable 5.2" and owly.model_name("Opus") == "Opus"
q = {"questions": [{"question": "Which colour?", "header": "C", "options": [{"label": "Red"}, {"label": "Blue"}]}]}
assert owly.question_for_device(q) == ("Which colour?", ["Red", "Blue"])
assert owly.question_for_device({"questions": q["questions"] * 2}) is None and owly.question_for_device({}) is None
out = owly.answered(q, "Which colour?", "Blue")["hookSpecificOutput"]
assert out["updatedInput"]["answers"] == {"Which colour?": "Blue"} and out["updatedInput"]["questions"] == q["questions"]
d = owly.Daemon()
m = {"sid": "a", "event": "TaskCreated", "step": {"id": "1", "name": "Build"}}; d.task_progress(m); assert m["todo"] == {"done": 0, "of": 1, "now": "Build"}
m = {"sid": "a", "event": "TaskCompleted", "step": {"id": "1", "name": "Build"}}; d.task_progress(m); assert m["todo"] == {"done": 1, "of": 1, "now": ""}
owly.OS_NAME = "mac"; owly.keys_allowed = lambda: False
pressed = []; real_press = owly.press; owly.press = lambda spec: pressed.append(spec)
assert "Accessibility" in owly.send_keys({"keys": "enter"}) and not pressed

async def question():
    wire = []
    d = owly.Daemon()
    async def raw(b):
        msg = json.loads(b); wire.append(msg)
        if msg.get("cmd") == "ask":
            asyncio.get_running_loop().call_later(0.1, d.received, (json.dumps({"cmd": "permission", "id": msg["id"], "decision": "option", "choice": 1}) + "\n").encode())
    d.send_raw = raw
    server = await asyncio.start_server(d.local_client, "127.0.0.1", 47998)
    script = ("import sys; sys.path.insert(0," + repr(BRIDGE) + "); import owly;"
              "owly.PORT=47998;\nclass A: agent,account,wait='claude','t',5\nowly.run_hook(A)")
    payload = json.dumps({"hook_event_name": "PreToolUse", "session_id": "s2", "cwd": "/x/p", "tool_name": "AskUserQuestion", "tool_input": q}, ensure_ascii=False)
    p = await asyncio.create_subprocess_exec(sys.executable, "-c", script, stdin=-1, stdout=-1, env={**os.environ, "PYTHONIOENCODING": "cp1252"})
    out, _ = await p.communicate(payload.replace("Which colour?", "Which colour?").encode("utf-8"))
    res = json.loads(out)["hookSpecificOutput"]
    assert res["updatedInput"]["answers"] == {"Which colour?": "Blue"} and res["permissionDecision"] == "allow", res
    assert [m for m in wire if m.get("cmd") == "ask"][0]["options"] == ["Red", "Blue"]
    # non-Latin text on a system whose default is not UTF-8
    p = await asyncio.create_subprocess_exec(sys.executable, "-c", script, stdin=-1, stdout=-1, env={**os.environ, "PYTHONIOENCODING": "cp1252"})
    await p.communicate(json.dumps({"hook_event_name": "UserPromptSubmit", "session_id": "s2", "cwd": "/x/p", "prompt": "fix — ā ž 漢"}, ensure_ascii=False).encode("utf-8"))
    await asyncio.sleep(0.2)
    assert wire[-1]["task"] == "fix — ā ž 漢", wire[-1]
    server.close()
asyncio.run(question())
print("question, transcript and key checks passed")

# ---- the flow of steps and the commit chain
assert owly.flow_step("TodoWrite", {}) is None and owly.flow_step("Read", {"file_path": "/p/a.py"}) == ["read", "a.py"]
steps = []
for kind, name in [("ask", "Fix it"), ("read", "a.py"), ("read", "b.py"), ("read", "a.py"), ("edit", "a.py"),
                   ("edit", "a.py"), ("run", "Run the tests"), ("done", "All good")]:
    owly.add_step(steps, kind, name, now=1000)
chain = owly.flow_list(steps, {"src/a.py": (3, 1)}, now=1130)
assert [c[1] for c in chain] == ["Finished", "Run the tests", "Edited a.py", "Read 2 files", "Prompt"], chain
assert chain[2][2] == "2 times \u00b7 +3 -1" and chain[3][2] == "a.py, b.py" and chain[0][3] == "2m", chain
for i in range(200):
    owly.add_step(steps, "edit", f"{'x' * 50}{i}.py")
assert len(steps) == 60 and len(json.dumps(owly.flow_list(steps))) < 2500
assert owly.git_log("/nonexistent") == [] and owly.ago(5) == "now" and owly.ago(7200) == "2h"
print("flow checks passed")

# ---- what was said between the steps
tr = pathlib.Path(tempfile.mkdtemp()) / "t.jsonl"
def line(kind, content, **more): return json.dumps({"type": kind, "message": {"content": content}, **more})
tr.write_text("\n".join([line("user", "do it"), line("assistant", [{"type": "text", "text": "Reading the files first."}]),
                          line("assistant", [{"type": "tool_use", "name": "Read"}]), line("user", [{"type": "tool_result"}], toolUseResult={}), "junk"]))
assert owly.last_said(tr) == "Reading the files first.", owly.last_said(tr)
tr.write_text("\n".join([line("assistant", [{"type": "text", "text": "old answer"}]), line("user", "new question")]))
assert owly.last_said(tr) == "" and owly.last_said("/nonexistent") == "" and owly.last_said(None) == ""
steps = []
for i in range(14):
    owly.add_step(steps, "say", ("word " * 60) + str(i))
chain = owly.flow_list(steps)
assert len(chain[0][2]) == 200 and len(chain[1][2]) <= 60 and len(json.dumps(chain)) < 3000, len(json.dumps(chain))
print("narration checks passed")

# ---- an answer in a wide script still fits one line on the device
big = {"cmd": "changes", "sid": "x", "flow": [["say", "क" * 40, "क" * 200, "1m"]] * 14,
       "log": [["a1b2c3d", "中" * 72, "1d", ""]] * 8, "list": [["नाम" * 6, "edit", 1, 1]] * 8}
small = owly.fitted(big)
assert len(owly.wire_line(small)) <= 5500 and small["flow"] and len(big["flow"]) == 14, len(owly.wire_line(small))
assert json.loads(owly.wire_line({"a": "क"}))["a"] == "क"
print("size checks passed")

# ---- several Owlys in one room: never guess, keep to the chosen one
assert owly.owly_code("Owly 3A7F") == "3A7F" and owly.owly_code("Owly Play 3A7F") == "3A7F"
assert owly.owly_code("Owly") == "" and owly.owly_code("Owly Play") == ""
assert owly.pick_owly(["Owly 3A7F"], "") == "Owly 3A7F"
assert owly.pick_owly(["Owly 3A7F", "Owly 91C0"], "") is None
assert owly.pick_owly(["Owly 3A7F", "Owly 91C0"], "91C0") == "Owly 91C0"
assert owly.pick_owly(["Owly 3A7F"], "91C0") is None and owly.pick_owly([], "") is None
print("device choice checks passed")

# ---- the music controls: which command moves the player, and nothing odd gets through
which = owly.shutil.which
try:
    owly.OS_NAME = "linux"
    owly.shutil.which = lambda name: "/bin/" + name if name == "playerctl" else None
    assert owly.seek_command(61.5) == ["playerctl", "position", "61.5"]
    assert owly.mode_command("repeat", {}) == ["playerctl", "loop", "Playlist"]  # off, then all, then one
    assert owly.mode_command("repeat", {"rep": 2}) == ["playerctl", "loop", "Track"]
    assert owly.mode_command("repeat", {"rep": 1}) == ["playerctl", "loop", "None"]
    assert owly.mode_command("shuffle", {"shuf": 0}) == ["playerctl", "shuffle", "On"]
    assert owly.mode_command("shuffle", {"shuf": 1}) == ["playerctl", "shuffle", "Off"]
    owly.shutil.which = lambda name: None
    assert owly.seek_command(5) is None and owly.mode_command("shuffle", {}) is None  # nothing to ask: nothing happens
    owly.OS_NAME = "mac"
    owly.output = lambda command, timeout=3: ""  # no player is open
    assert owly.seek_command(5) is None and owly.mode_command("repeat", {"app": "Safari"}) is None
    owly.shutil.which = lambda name: "/bin/media-control" if name == "media-control" else None
    assert owly.seek_command(90) == ["media-control", "seek", "90"]
    assert owly.mode_command("repeat", {"rep": 2}) == ["media-control", "repeat", "track"]
    assert owly.mode_command("shuffle", {"shuf": 1}) == ["media-control", "shuffle", "off"]
    owly.shutil.which = lambda name: None
    assert owly.mode_command("repeat", {"app": "Music", "rep": 0}) == \
        ["osascript", "-e", 'tell application "Music" to set song repeat to all']
    assert owly.mode_command("shuffle", {"app": "Spotify", "shuf": 0}) == \
        ["osascript", "-e", 'tell application "Spotify" to set shuffling to true']
    ran = []
    owly.output = lambda command, timeout=3: ran.append(command) or ""
    owly.OS_NAME = "linux"
    owly.shutil.which = lambda name: "/bin/playerctl"
    async def seeks():
        for bad in ("5", None, -3, float("nan"), 10 ** 9, True and "x"):
            await owly.seek(bad)  # not a number a player should be given
        assert ran == []
        await owly.seek(12.34)
        assert ran == [["playerctl", "position", "12.3"]], ran
    asyncio.run(seeks())
finally:
    owly.shutil.which = which
print("music control checks passed")

# ---- agent sync: an interrupted turn, helpers, and the hooks Owly has installed
def transcript(*records):
    path = os.path.join(tempfile.mkdtemp(), "t.jsonl")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(json.dumps(r) for r in records) + "\n")
    return path
ask = {"type": "user", "message": {"role": "user", "content": "fix it"}}
work = {"type": "assistant", "message": {"role": "assistant", "content": [{"type": "text", "text": "On it"}]}}
stop_text = {"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": "[Request interrupted by user]"}]}}
stop_tool = {"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": "[Request interrupted by user for tool use]"}]}}
result = {"type": "user", "message": {"role": "user", "content": [{"type": "tool_result", "content": "ok"}]}}
assert owly.was_interrupted(transcript(ask, work, stop_text))
assert owly.was_interrupted(transcript(ask, work, stop_tool))
assert owly.was_interrupted(transcript(ask, work, {"type": "summary"}, stop_text))  # other records between do not matter
assert not owly.was_interrupted(transcript(ask, work))
assert not owly.was_interrupted(transcript(ask, work, stop_text, work))  # it carried on
assert not owly.was_interrupted(transcript(ask, work, result))
assert owly.was_interrupted(transcript(stop_text, {**work, "isSidechain": True}))  # a helper's words are not the turn carrying on
assert not owly.was_interrupted(transcript(ask, {**stop_text, "isSidechain": True}))
assert not owly.was_interrupted("/nonexistent") and not owly.was_interrupted(None)
broken = transcript(ask)
with open(broken, "a") as f: f.write("{not json\n")
assert not owly.was_interrupted(broken)

async def interrupted_session():
    wire = []
    d = owly.Daemon()
    async def raw(b): wire.append(json.loads(b))
    d.send_raw = raw
    path = transcript(ask, work)
    d.transcripts["abc"] = path
    d.memory["agent", "abc"] = (time.time() - 10, {"cmd": "agent", "sid": "abc", "agent": "claude", "state": "running", "msg": "core2"})
    d.memory["usage", "work"] = (time.time() - 10, {"cmd": "usage", "acct": "work"})  # not a session: left alone
    async def one_round():
        task = asyncio.create_task(d.watch_interrupts())
        await asyncio.sleep(3.3)
        task.cancel()
    await one_round()
    assert wire == [], wire  # nothing said it stopped
    with open(path, "a", encoding="utf-8") as f:
        f.write(json.dumps(stop_text) + "\n")
    await one_round()
    assert len(wire) == 1 and wire[0]["state"] == "idle" and wire[0]["msg"] == "Interrupted" and wire[0]["sid"] == "abc", wire
    await one_round()
    assert len(wire) == 1, "said twice"
asyncio.run(interrupted_session())

sent_local.clear()
for event, extra in (("SubagentStart", {"agent_type": "Explore"}), ("SubagentStop", {}), ("PreCompact", {}),
                     ("PostToolUseFailure", {"tool_name": "Bash"}),
                     ("PostToolUseFailure", {"tool_name": "Bash", "is_interrupt": True}), ("Interrupt", {})):
    sys.stdin = io.StringIO(json.dumps({"hook_event_name": event, "session_id": "abc", "cwd": "/x/core2",
                                        "transcript_path": "/x/t.jsonl", **extra}))
    sys.stdout = io.StringIO()
    owly.run_hook(A)
    assert sys.stdout.getvalue() == "", event
    sys.stdout = sys.__stdout__
assert [(m.get("state"), m.get("doing") or m.get("msg")) for m in sent_local[-6:]] == [
    ("running", "Helper: Explore"), ("running", "Helper finished"), ("running", "Making room"),
    ("running", "Bash failed"), ("idle", "Interrupted"), ("idle", "Interrupted")], sent_local[-6:]
assert all(m["tp"] == "/x/t.jsonl" for m in sent_local[-6:])

version = owly.claude_version
try:
    owly.claude_version = lambda: (2, 1, 143)
    assert owly.claude_events() == owly.CLAUDE_EVENTS + owly.CLAUDE_NEWER
    owly.claude_version = lambda: (2, 0, 9)
    assert owly.claude_events() == owly.CLAUDE_EVENTS  # too old to know the newer ones: they are not added
    owly.claude_version = lambda: None
    assert owly.claude_events() == owly.CLAUDE_EVENTS
    folder = tempfile.mkdtemp()
    assert owly.hook_report(folder) == ([], owly.CLAUDE_EVENTS, [])  # no settings at all
    class B(A): wait, uninstall, config_dir = 30, False, None
    owly.install_into(B, __import__("pathlib").Path(folder) / "settings.json", owly.CLAUDE_EVENTS)
    have, missing, gone = owly.hook_report(folder)
    assert sorted(have) == sorted(owly.CLAUDE_EVENTS) and missing == [] and gone == [], (have, missing, gone)
    settings = json.load(open(os.path.join(folder, "settings.json")))
    settings["hooks"]["Stop"].append({"hooks": [{"type": "command", "command": "echo mine"}]})  # yours stay yours
    settings["hooks"]["Stop"][0]["hooks"][0]["args"][0] = "/nonexistent/owly.py"
    json.dump(settings, open(os.path.join(folder, "settings.json"), "w"))
    assert owly.hook_report(folder)[2] == ["/nonexistent/owly.py"], owly.hook_report(folder)
    assert not owly.daemon_up() or True  # depends on the computer: only that it answers
finally:
    owly.claude_version = version
print("agent sync checks passed")

# ---- the deck's own keys, as the commands that would be run (nothing is pressed)
ran, kept = [], (owly.checked, owly.OS_NAME, owly.shutil.which)
owly.checked = lambda command: ran.append(command)
owly.press = real_press
try:
    owly.OS_NAME = "mac"
    owly.press("ctrl+`")
    owly.press("mod+/")
    owly.press("mod+shift+p")
    assert ran == [["osascript", "-e", 'tell application "System Events" to key code 50 using {control down}'],
                   ["osascript", "-e", 'tell application "System Events" to key code 44 using {command down}'],
                   ["osascript", "-e", 'tell application "System Events" to keystroke "p" using {command down, shift down}']], ran
    ran.clear()
    owly.OS_NAME = "linux"
    owly.shutil.which = lambda name: "/usr/bin/xdotool" if name == "xdotool" else None
    os.environ.pop("WAYLAND_DISPLAY", None)
    owly.press("ctrl+`")
    owly.press("mod+/")
    assert ran == [["xdotool", "key", "--clearmodifiers", "ctrl+grave"], ["xdotool", "key", "--clearmodifiers", "ctrl+slash"]], ran
    ran.clear()
    owly.shutil.which = lambda name: "/usr/bin/ydotool" if name == "ydotool" else None
    owly.press("ctrl+`")
    assert ran == [["ydotool", "key", "29:1", "41:1", "41:0", "29:0"]], ran
    for spec in {k for a in owly.starter_actions() for k in (a.get("keys") if isinstance(a.get("keys"), list) else [a.get("keys")]) if k}:
        for system in ("mac", "linux"):
            for key in owly.keys_of(spec)[-1:]:
                assert len(key) > 1 or key.isalnum() or key in (owly.MAC_CODES if system == "mac" else owly.EVDEV), (spec, key)
finally:
    owly.checked, owly.OS_NAME, owly.shutil.which = kept
print("deck key checks passed")

# ---- a key that means one thing in an editor and another in a terminal or a browser
sent = []
owly.keys_allowed = lambda: True
owly.press = lambda spec: sent.append(("keys", spec))
owly.type_text = lambda text: sent.append(("type", text))
action = {"label": "New chat", "icon": "new", **owly.NEW_CHAT, "keys": "mod+shift+o"}
for front, want in (("Code", ("keys", "mod+shift+esc")), ("main.py - owly - Visual Studio Code", ("keys", "mod+shift+esc")),
                    ("Cursor", ("keys", "mod+shift+esc")), ("Terminal", ("type", "/clear")), ("iTerm2", ("type", "/clear")),
                    ("Windows PowerShell", ("type", "/clear")), ("Google Chrome", ("keys", "mod+shift+o")),
                    ("Claude", ("keys", "mod+shift+o")), ("Xcode", ("keys", "mod+shift+o")), ("", ("keys", "mod+shift+o"))):
    owly.foreground_app = lambda front=front: front
    sent.clear()
    assert owly.send_keys(action) == "", front
    assert sent == [want], (front, sent)
assert owly.in_front({"keys": "a", "when": [{"app": "(", "keys": "b"}]}) == {"keys": "a", "when": [{"app": "(", "keys": "b"}]}  # a bad pattern is skipped
assert owly.upgraded([{"label": "New chat", "icon": "new", "keys": "mod+shift+o"}]) == [{"label": "New chat", "icon": "new", "keys": "mod+shift+o", **owly.NEW_CHAT}]
mine = {"label": "New chat", "icon": "new", "keys": "mod+n"}
assert owly.upgraded([mine]) == [mine]  # what you changed stays
assert [a for a in owly.starter_actions() if a["label"] == "New chat"][0]["when"] == owly.NEW_CHAT["when"]
assert not [a for a in owly.starter_actions() if a["label"] != "New chat" and "when" in a]
print("app-aware key checks passed")

# ---- place and weather: nothing leaves the computer here, the lookups are answered from a table
asked = []
def fake_web(address, timeout=10):
    asked.append(address)
    if "geocoding" in address:
        return {"results": [{"name": "Springfield", "latitude": 39.7817, "longitude": -89.6501, "country": "US"}]} if "Springfield" in address else {}
    return {"current": {"temperature_2m": 21.44, "weather_code": 61, "is_day": 0, "wind_speed_10m": 12.6},
            "daily": {"temperature_2m_max": [24.5], "temperature_2m_min": [-3.4], "precipitation_probability_max": [80]}}
owly.web_json = fake_web
assert owly.find_place("Springfield") == {"name": "Springfield", "lat": 39.782, "lon": -89.65}
assert owly.find_place("Nowhere") is None
assert "name=Springfield" in asked[0] and "count=1" in asked[0]
assert owly.place_message({"name": "A" * 40, "lat": 1.5, "lon": 2.5}) == {"cmd": "place", "name": "A" * 23, "lat": 1.5, "lon": 2.5}
assert owly.place_message(None) == {"cmd": "place", "off": True}
got = owly.fetch_weather({"lat": 39.782, "lon": -89.65})
assert got == {"cmd": "weather", "t": 214, "code": 61, "day": 0, "hi": 24, "lo": -3, "rain": 80, "wind": 13}, got
assert "latitude=39.782" in asked[-1] and "forecast_days=1" in asked[-1] and "owly" not in asked[-1].lower().replace("owly-bridge", "")
assert owly.weather_message({"current": {}}) is None and owly.weather_message({}) is None
assert owly.weather_message({"current": {"temperature_2m": 1, "weather_code": 0}, "daily": {"temperature_2m_max": [], "temperature_2m_min": [0], "precipitation_probability_max": [0]}}) is None
assert owly.weather_message({"current": {"temperature_2m": 1, "weather_code": 0}, "daily": {"temperature_2m_max": [2], "temperature_2m_min": [0], "precipitation_probability_max": [None]}})["rain"] == 0
assert owly.parse_here("48.8566 2.3522") == (48.8566, 2.3522)
assert owly.parse_here("Latitude: -33.8688\nLongitude: 151.2093\nAccuracy: 65 m") == (-33.8688, 151.2093)
assert owly.parse_here("0.0 0.0") is None and owly.parse_here("nothing") is None and owly.parse_here("95.0 10.0") is None
with tempfile.TemporaryDirectory() as folder:
    owly.PLACE_FILE = pathlib.Path(folder) / "sub" / "place.json"
    assert owly.read_place() is None
    owly.run_place(type("A", (), {"off": False, "here": False, "name": ["Springfield"]}))
    assert owly.read_place() == {"name": "Springfield", "lat": 39.782, "lon": -89.65}
    assert sent_local[-1]["cmd"] == "place" and sent_local[-1]["name"] == "Springfield"
    owly.run_place(type("A", (), {"off": True, "here": False, "name": []}))
    assert owly.read_place() is None and sent_local[-1] == {"cmd": "place", "off": True}
    owly.PLACE_FILE.parent.mkdir(exist_ok=True)
    owly.PLACE_FILE.write_text('{"name": 5}')
    assert owly.read_place() is None  # damaged: no place, no crash
print("place and weather checks passed")

# ---- a town typed on Owly is looked up by the bridge, and the answer goes back
async def typed_town():
    d = owly.Daemon(); told = []
    async def send(m): told.append(m); return True
    d.send = send
    owly.find_place = lambda name: {"name": name, "lat": 1.5, "lon": 2.5} if name == "Paris" else None
    owly.fetch_weather = lambda place: {"cmd": "weather", "t": 100, "code": 0, "day": 1, "hi": 9, "lo": 3, "rain": 0, "wind": 5}
    with tempfile.TemporaryDirectory() as folder:
        owly.PLACE_FILE = pathlib.Path(folder) / "place.json"
        await d.find_for_device("Paris")
        assert [m["cmd"] for m in told] == ["place", "weather"] and told[0]["name"] == "Paris", told
        assert json.loads(owly.PLACE_FILE.read_text())["name"] == "Paris"
        told.clear(); await d.find_for_device("Nowhere")
        assert told == [{"cmd": "did", "what": "place", "host": owly.HOST, "problem": "Not found"}], told
        owly.find_place = lambda name: (_ for _ in ()).throw(OSError("offline"))
        told.clear(); await d.find_for_device("Paris")
        assert told[0]["problem"] == "No internet", told
asyncio.run(typed_town())
print("typed town checks passed")


async def play_mode_watch():
    d = owly.Daemon()
    seen = []

    async def watch():
        seen.append("watching")
        await asyncio.sleep(60)

    d.watch_games = watch
    d.received(b'{"cmd":"play","on":true}\n{"cmd":"play","on":true}\n')  # said twice, watched once
    await asyncio.sleep(0.01)
    task = d.game_watch
    assert seen == ["watching"] and task, seen
    d.received(b'{"cmd":"play","on":false}\n')
    await asyncio.sleep(0.01)
    assert task.cancelled() and d.game_watch is None


asyncio.run(play_mode_watch())
print("play mode checks passed")

# ---- the Bluetooth link, with a stand-in for bleak: connect, say hello, listen, drop, and stop what was watching
async def bluetooth_link():
    written, links = [], []

    class Link:
        def __init__(self, device, disconnected_callback):
            self.drop, self.services = disconnected_callback, self
            links.append(self)

        async def __aenter__(self):
            return self

        async def __aexit__(self, *_):
            return False

        def get_characteristic(self, uuid):
            return type("Rx", (), {"max_write_without_response_size": 40})

        async def start_notify(self, uuid, heard):
            self.heard = heard

        async def write_gatt_char(self, rx, data, response):
            assert len(data) <= 40 and response, len(data)
            written.append(bytes(data))

    one, two = (type("Device", (), {"name": name}) for name in ("Owly 3A7F", "Owly 11B2"))
    in_range = {"Owly 3A7F": one, "Owly 11B2": two}

    async def owlys_in_range():
        return in_range

    kept = {name: getattr(owly, name) for name in ("owlys_in_range", "chosen_code", "keep_code", "sync_config", "load_actions")}
    before = {name: sys.modules.get(name) for name in ("bleak",)}
    codes = []
    sys.modules["bleak"] = type("bleak", (), {"BleakClient": Link, "BleakScanner": None})
    owly.owlys_in_range, owly.keep_code, owly.chosen_code = owlys_in_range, codes.append, lambda: ""
    owly.sync_config, owly.load_actions = dict, list
    try:
        d = owly.Daemon()

        async def quiet():
            await asyncio.sleep(60)

        d.watch_media = d.watch_accounts = d.watch_notes = quiet
        assert await d.find_owly("") == (None, None), "two in range: it must not guess"
        del in_range["Owly 11B2"]
        assert await d.find_owly("") == (one, "Owly 3A7F")
        staying = asyncio.create_task(d.stay_connected(one, "Owly 3A7F", ""))
        await asyncio.sleep(0.05)
        assert codes == ["3A7F"], codes
        said = [json.loads(line) for line in b"".join(written).splitlines()]
        assert [m.get("cmd") for m in said] == [None, "hello", "actions"] and "time" in said[0], said
        links[0].heard(None, bytearray(b'{"cmd":"di'))
        d.dirty = False
        links[0].heard(None, bytearray(b'rty"}\n'))
        assert d.dirty, "a message in two pieces"
        assert len(d.started) == 3, d.started
        links[0].drop(None)
        await asyncio.wait_for(staying, 1)
        await asyncio.sleep(0)
        assert not d.started, "still watching after the link dropped"
    finally:
        for name, was in kept.items():
            setattr(owly, name, was)
        for name, was in before.items():
            if was is None:
                sys.modules.pop(name, None)
            else:
                sys.modules[name] = was
asyncio.run(bluetooth_link())
print("bluetooth link checks passed")

# ---- an ended session leaves nothing behind
d = owly.Daemon()
d.tasks["s"] = {"1": True}
d.projects["s"] = "/p"
d.remember_agent({"cmd": "agent", "sid": "s", "state": "running"})
d.remember_agent({"cmd": "agent", "sid": "s", "state": "gone"})
assert not d.tasks and not d.projects and not d.memory and not d.times
print("ended session checks passed")
