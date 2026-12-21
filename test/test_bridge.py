# SPDX-License-Identifier: Apache-2.0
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
pressed = []; owly.press = lambda spec: pressed.append(spec)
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
