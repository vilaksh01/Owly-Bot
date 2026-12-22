# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Every agent screen and button, end to end: Claude Code's hooks -> bridge -> Bluetooth -> device.

A stand-in Claude session works in a throwaway git project; this script presses the device's screen
over USB and reads back what it shows. The bridge is started here, with stand-ins for the clipboard
tool and `code`, so your clipboard and editor are left alone.

Needs: Owly on USB and paired with this computer, no other bridge running, and pyserial.
    python test/agents_e2e.py            (OWLY_PORT=/dev/... to choose the serial port)
macOS only as written: the stand-in is called pbcopy.
"""
import glob, json, os, re, struct, subprocess, sys, tempfile, time, zlib, serial

BRIDGE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "bridge")
PYTHON = os.path.join(BRIDGE, ".venv", "bin", "python")
if not os.path.exists(PYTHON): PYTHON = sys.executable
S = tempfile.mkdtemp(prefix="owly-e2e-")
REPO = S + "/demo-app"
PROMPT = "Add a dark mode toggle to the settings screen and remember the choice after a restart"
REPLY = "I added the toggle and saved the choice. Run the app to check it looks right."
KEYS = [(195, 118), (240, 70), (295, 214)]  # h, i, OK on the on-screen keyboard

def prepare():
    os.makedirs(S + "/bin"); os.makedirs(REPO); os.makedirs(S + "/shots")
    for name, script in (("pbcopy", 'cat > "%s/clipboard.txt"' % S), ("code", 'echo "$@" > "%s/opened.txt"' % S)):
        with open(f"{S}/bin/{name}", "w") as f: f.write("#!/bin/sh\n" + script + "\n")
        os.chmod(f"{S}/bin/{name}", 0o755)
    git = lambda *a: subprocess.run(["git", "-C", REPO, "-c", "user.name=Test", "-c", "user.email=test@example.invalid", *a], check=True)
    git("init", "-q", "-b", "main")
    open(REPO + "/settings.py", "w").write('THEME = "dark"\n'); open(REPO + "/README.md", "w").write("hello\n")
    git("add", "-A"); git("commit", "-qm", "Create the settings screen with its first options")
    open(REPO + "/settings.py", "w").write('THEME = "light"\nTOGGLE = True\n')
    open(REPO + "/toggle_widget.py", "w").write("notes\n")

prepare()
bridge = subprocess.Popen([PYTHON, "-u", BRIDGE + "/owly.py", "run"], stdout=open(S + "/bridge.log", "w"),
                          stderr=subprocess.STDOUT, env={**os.environ, "PATH": S + "/bin" + os.pathsep + os.environ["PATH"]})
import atexit
atexit.register(bridge.terminate)
ports = [os.environ.get("OWLY_PORT")] if os.environ.get("OWLY_PORT") else \
    glob.glob("/dev/cu.usbserial*") + glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*")
if not ports: sys.exit("no serial port: plug Owly in, or set OWLY_PORT")
port = serial.Serial(); port.port = ports[0]; port.baudrate = 115200
port.timeout = 0.3; port.dtr = False; port.rts = False; port.open()
results = []
KEYS = [(195, 118), (240, 70), (295, 214)]  # h, i, OK

def say(cmd, wait=0.6, until=None):
    while port.in_waiting:  # nothing the device said in between is thrown away
        old = port.readline().decode("utf-8", "replace").rstrip()
        if re.search(r"^ble:|Guru|task_wdt|abort\(\)|^rst:", old): print("      [device", time.strftime("%X"), "before", cmd + "]", old)
    port.write((cmd + "\n").encode()); lines = []; end = time.time() + wait
    while time.time() < end:
        line = port.readline().decode("utf-8", "replace").rstrip()
        if line:
            lines.append(line)
            if re.search(r"Guru|task_wdt|abort\(\)|^rst:", line): print("!!! DEVICE:", line)
            if line.startswith("ble:"): print("      [device", time.strftime("%X"), "during", cmd + "]", line)
            if until and line == until: break
    return lines

def texts():
    out = []
    for l in say("texts", 4, "text end"):
        m = re.match(r"text (-?\d+),(-?\d+) (.*)", l)
        if m: out.append((int(m[1]), int(m[2]), m[3]))
    return out

def find(word, exact=True):
    for x, y, t in texts():
        if (t == word) if exact else (word in t): return x, y
    return None

def has(word): return find(word, False) is not None

def tap(word, exact=True, wait=1.2):
    at = find(word, exact)
    if not at:
        check(f"tap '{word}'", False, "not on screen: " + " | ".join(t for _, _, t in texts())); return False
    say(f"touch {at[0]} {at[1]}", wait); return True

def check(name, good, detail=""):
    good = bool(good); results.append((name, good)); print(("PASS " if good else "FAIL ") + name + ("" if good else "   " + str(detail)[:300]))
    if not good:
        for l in say("who", 1) + say("?", 1) + say("mem", 1): print("      ", l)

def wait_for(word, limit=8):
    end = time.time() + limit
    while time.time() < end:
        if find(word, False): return True
        time.sleep(0.3)
    return False

def audit(where, shortened=False):  # shortened: rows that open in full on a tap may end in "..."
    bad = [l for l in say("audit", 2.5) if l.startswith("audit") and not l.startswith("audit done")
           and not (shortened and l.startswith("audit short"))]
    check(f"layout: {where}", not bad, "; ".join(bad))

def linked(limit=45):
    end = time.time() + limit
    while time.time() < end:
        if any("bridge=1" in l for l in say("who", 1)): return True
    return False

def shot(name):
    print("      [screenshot", name, "]")
    port.reset_input_buffer(); port.write(b"shot\n"); end, raw = time.time() + 8, b""
    while time.time() < end:
        line = port.readline()
        if line.startswith(b"SHOT "):
            port.timeout = 20; raw = port.read(int(line.split()[1])); port.timeout = 0.3; break
    if len(raw) == 320 * 240 * 2:
        rows = b""
        for y in range(240):
            rows += b"\0"
            for x in range(320):
                v = raw[(y*320+x)*2] | raw[(y*320+x)*2+1] << 8
                rows += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
        c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
        open(f"{S}/shots/{name}.png", "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", 320, 240, 8, 2, 0, 0, 0))
            + c(b"IDAT", zlib.compress(rows)) + c(b"IEND", b""))
    linked()

ENV = {**os.environ, "CLAUDE_PROJECT_DIR": REPO}
ENV.pop("CLAUDE_CONFIG_DIR", None)
def hook_start(event, extra=None, wait=None):
    data = {"session_id": "e2e-owly", "cwd": REPO, "hook_event_name": event,
            "transcript_path": S + "/transcript.jsonl", **(extra or {})}
    args = [PYTHON, BRIDGE + "/owly.py", "hook", "claude", "--account", "e2e"]
    if wait: args += ["--wait", str(wait)]
    p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env=ENV)
    p.stdin.write(json.dumps(data)); p.stdin.close(); return p

def hook(event, extra=None):
    p = hook_start(event, extra); out = p.stdout.read(); p.wait()
    return json.loads(out) if out.strip() else None

def finished(p, limit=40):
    try: p.wait(limit)
    except subprocess.TimeoutExpired: p.kill(); return "timeout"
    out = p.stdout.read()
    return json.loads(out) if out.strip() else None

def edit(): return {"tool_name": "Edit", "tool_input": {"file_path": REPO + "/settings.py", "old_string": "dark", "new_string": "light\nTOGGLE = True"}}
def bash(c): return {"tool_name": "Bash", "tool_input": {"command": c}}

open(S + "/transcript.jsonl", "w").write(json.dumps({"type": "assistant", "message": {"content": [
    {"type": "text", "text": "The setting is stored in settings.py, so I will add the toggle there first and then the control."}]}}) + "\n")
for f in ("clipboard.txt", "opened.txt"):
    if os.path.exists(f"{S}/{f}"): os.remove(f"{S}/{f}")

def open_session():
    if find("Actions"): return True
    say("page 0", 0.8); say("page 3", 1.2)
    return wait_for("demo-app") and tap("demo-app", False, 3)

def act(key, exact=True):
    open_session(); tap("Actions"); return tap(key, exact)

# ---- the session appears and its screens
check("device linked to the bridge", linked(90))
time.sleep(5)
say("page 0", 1)
hook("SessionStart", {"model": "claude-sonnet-5-5"})
hook("UserPromptSubmit", {"prompt": PROMPT})
hook("PreToolUse", {"tool_name": "Read", "tool_input": {"file_path": REPO + "/settings.py"}})
hook("PreToolUse", edit()); hook("PostToolUse", edit())
say("page 3", 1.5)
audit("agents list")
tap("demo-app", False, 4)
check("session opens on Live with four tabs", all(find(w) for w in ("Live", "Files", "Commits", "Actions")))
check("Live shows what you asked", has("Prompt"))
check("Live shows the file edit", has("Edited settings.py"), [t for *_, t in texts()])
check("Live shows the reply as it goes", has("Reply"), [t for *_, t in texts()])
audit("Live", True)
if tap("Prompt", True):
    check("a step opens in full", has(PROMPT[:100]) and find("Close") is not None, [t for *_, t in texts()])
    audit("reader"); tap("Close")
tap("Files", True, 3)
check("Files lists the changes", has("files changed") and has("settings.py") and has("toggle_widget.py"), [t for *_, t in texts()])
audit("Files")
tap("Commits", True, 2)
check("Commits shows uncommitted work and the last commit", has("not committed") and has("Create the settings"), [t for *_, t in texts()])
audit("Commits", True)
if tap("Create the settings", False):
    check("a commit opens in full", has("first options"), [t for *_, t in texts()]); audit("commit reader"); tap("Close")
tap("Actions")
keys = ("Stop", "Steer", "Recap", "Copy reply", "Open project", "Notify me")
check("Actions has its six keys", all(find(k) for k in keys), [t for *_, t in texts()])
audit("Actions")

# ---- the link drops and comes back
def elapsed():
    for x, y, t in texts():
        if re.fullmatch(r"\d+:\d\d", t) and 25 < y < 60: return int(t.split(":")[0]) * 60 + int(t.split(":")[1])
before = elapsed()
shot("link")
time.sleep(5)
after = elapsed()
check("after a Bluetooth drop you are still in the session", find("Actions") is not None, [t for *_, t in texts()])
check("its clock carries on", before is not None and after is not None and after > before, (before, after))
open_session()

# ---- steering
tap("Steer"); check("Steer offers ready messages", find("Run the tests") and find("Type your own..."))
audit("composer")
tap("Run the tests", True, 1.5)
check("Live says the message is waiting", has("Sent, waiting"), [t for *_, t in texts()])
out = hook("PostToolUse", edit())
check("Steer reaches Claude at its next step", "Run the tests" in json.dumps(out), out)
check("it is delivered only once", hook("PostToolUse", edit()) is None)
t = time.time()
while has("Sent, waiting") and time.time() - t < 6: time.sleep(0.3)
print("      card cleared after", round(time.time() - t, 1), "s")
check("the waiting card goes once delivered", not has("Sent, waiting"), [t for *_, t in texts()])
act("Recap")
out = hook("PostToolUse", edit())
check("Recap asks Claude what is done and left", "what have you done" in json.dumps(out), out)
act("Steer"); tap("Type your own...")
time.sleep(0.5)
for x, y in KEYS: say(f"touch {x} {y}", 0.5)
out = hook("PostToolUse", edit())
check("a typed message reaches Claude", "from their Owly device: hi" in json.dumps(out), out)
act("Steer"); tap("Keep it simple")
out = hook("Stop", {"last_assistant_message": REPLY})
check("a message sent as it finishes keeps it going", (out or {}).get("decision") == "block" and "Keep it simple" in out["reason"], out)

# ---- stop, which asks twice
hook("PreToolUse", bash("make test")); time.sleep(1)
act("Stop")
check("Stop asks for a second tap", find("Tap again") is not None, [t for *_, t in texts()])
time.sleep(4)
check("one tap alone stops nothing", hook("PreToolUse", bash("make test")) is None and find("Stop") is not None)
act("Stop"); tap("Tap again", True, 1)
out = hook("PreToolUse", bash("make deploy"))
check("Stop halts the agent and blocks the call", bool(out) and out.get("continue") is False
      and out["hookSpecificOutput"]["permissionDecision"] == "deny", out)

# ---- ping, copy, open, dismiss
hook("UserPromptSubmit", {"prompt": PROMPT}); hook("PreToolUse", bash("make test")); time.sleep(1)
act("Notify me")
check("Notify me turns on", find("Notifying") is not None, [t for *_, t in texts()])
hook("Stop", {"last_assistant_message": REPLY}); time.sleep(1.5)
audit("finished, with ping")
time.sleep(5)
open_session(); tap("Live", True, 2)
check("Live shows the reply when finished", has("Reply") and has("I added the toggle"), [t for *_, t in texts()])
audit("Live finished", True)
act("Copy reply", True); time.sleep(2)
got = open(f"{S}/clipboard.txt").read() if os.path.exists(f"{S}/clipboard.txt") else None
check("Copy reply puts the whole reply on the clipboard", got == REPLY, got)
audit("after copy"); time.sleep(4)
act("Open project"); time.sleep(2)
got = open(f"{S}/opened.txt").read().strip() if os.path.exists(f"{S}/opened.txt") else None
check("Open project opens the right folder", got == REPO, got)
time.sleep(4)
act("Dismiss", True)
say("page 3", 1.5)
check("Dismiss removes the session", not has("demo-app"), [t for *_, t in texts()])

# ---- approvals
def ask(command):
    hook("PreToolUse", bash(command))
    p = hook_start("PermissionRequest", bash(command), wait=30); time.sleep(3); return p
p = ask("rm -rf build && make all")
check("a permission request fills the screen", has("Allow Bash?") and has("rm -rf build"), [t for *_, t in texts()])
audit("approval")
at = find("Approve")
if at:
    say(f"touch {at[0]} {at[1]}", 1.5)
    check("a brush of Approve does nothing", p.poll() is None)
    say(f"press {at[0]} {at[1]} 1800", 2.5)
out = finished(p, 10)
check("holding Approve allows it", "allow" in json.dumps(out), out)
p = ask("git push --force"); tap("Deny")
out = finished(p, 10)
check("Deny refuses it", "deny" in json.dumps(out), out)
p = ask("echo later")
check("Later's request is still waiting before the tap", p.poll() is None)
tap("Later")
out = finished(p, 10)
check("Later leaves it for the computer", out is None, out)
q = {"tool_name": "AskUserQuestion", "tool_input": {"questions": [{"question": "Which control should the dark mode setting use?",
     "header": "Control", "multiSelect": False, "options": [{"label": "A switch", "description": "x"}, {"label": "A list", "description": "y"}]}]}}
p = hook_start("PreToolUse", q, wait=30); time.sleep(3)
check("a question shows its answers", has("Which control") and find("A switch") is not None, [t for *_, t in texts()])
audit("question"); tap("A list")
out = finished(p, 10)
check("the tapped answer goes back to Claude", "A list" in json.dumps((out or {}).get("hookSpecificOutput", {}).get("updatedInput", {}).get("answers")), out)

hook("SessionEnd"); say("page 0", 1)
passed = sum(g for _, g in results)
print(f"\n{passed}/{len(results)} passed   (screenshots and bridge log in {S})")
sys.exit(0 if passed == len(results) else 1)
