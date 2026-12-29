#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Everything a change has to pass, in one command. CI runs this too.

    python3 tools/check.py            all of it (needs PlatformIO)
    python3 tools/check.py --quick    what runs in seconds, without building the firmware
"""
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"
APP_SLOT = 0x640000  # see firmware/platformio.ini
SIZE_LIMIT = APP_SLOT * 9 // 10  # updates need the room, and so does whatever comes next

# What each layer may include (docs/ARCHITECTURE.md).
MAY_USE = {
    "core": {"core"},
    "hal": {"core", "hal"},
    "net": {"core", "hal", "net"},
    "services": {"core", "hal", "net", "services", "ui", "script"},
    "ui": {"core", "hal", "net", "services", "ui"},
    "apps": {"core", "hal", "net", "services", "ui", "apps", "script"},
    "script": {"core", "hal", "net", "script"},
}
# Where the code does not follow that yet. This list may only get shorter.
KNOWN = """
core/settings.cpp hal/power.h
hal/fx.cpp apps/apps.h ui/ui.h ui/ui_kit.h
hal/power.cpp net/ble.h net/net.h services/alarms.h
net/ble.cpp apps/pet.h services/protocol.h ui/ui_kit.h
net/net.cpp apps/apps.h script/script.h ui/ui_kit.h
script/script.cpp apps/apps.h
services/protocol.cpp apps/pet.h
services/sync.cpp apps/apps.h
ui/app_icons.cpp script/script.h
ui/quick.cpp apps/apps.h
ui/ui.cpp apps/apps.h apps/focus.h apps/welcome.h
"""
SECRETS = re.compile(r"-----BEGIN [A-Z ]*PRIVATE KEY|sk-ant-[\w-]{20}|AIza[\w-]{30}|gh[pousr]_[A-Za-z0-9]{30}|AKIA[0-9A-Z]{16}")


def layers():
    known = {(line.split()[0], include) for line in KNOWN.split("\n") if line for include in line.split()[1:]}
    found = set()
    for path in SRC.rglob("*"):
        where = path.relative_to(SRC).as_posix()
        layer = where.split("/")[0]
        if path.suffix in (".cpp", ".h") and layer in MAY_USE:
            for include in re.findall(r'#include "([a-z_]+/[^"]+)"', path.read_text(encoding="utf-8")):
                other = include.split("/")[0]
                if other in MAY_USE and other not in MAY_USE[layer]:
                    found.add((where, include))
    for where, include in sorted(found - known):
        print(f"  {where} may not include {include}")
    for where, include in sorted(known - found):
        print(f"  {where} no longer includes {include}: take it off the list in tools/check.py")
    return found == known


# PlatformIO's tool-cppcheck (cppcheck 2.22). Pinned, because a newer cppcheck finds new things: an unpinned one meant a
# change passed on a machine with 2.11 and failed in CI with 2.22.
CPPCHECK = "1.22200.0"


def analyse(pio):
    # Our code only. Given the libraries' headers, cppcheck fails inside one and then silently skips
    # every file that includes it.
    tool = Path.home() / ".platformio" / "packages" / "tool-cppcheck" / "cppcheck"
    try:
        installed = json.loads((tool.parent / "package.json").read_text(encoding="utf-8")).get("version")
    except (OSError, ValueError):
        installed = None
    if installed != CPPCHECK and not run(pio, "pkg", "install", "-g", "-t", f"platformio/tool-cppcheck@{CPPCHECK}"):
        return False
    return run(str(tool.with_suffix(".exe") if os.name == "nt" else tool), "--quiet", "--error-exitcode=1",
               "--enable=warning,performance,portability", "--language=c++", "--std=c++17", "--inline-suppr",
               "--suppress=missingInclude", "--suppress=missingIncludeSystem", "--suppress=unknownMacro",
               # Style checks that cppcheck 2.2x added. They fire on plain structs, hardware casts and the generated
               # font files.
               "--suppress=uninitMemberVarNoCtor", "--suppress=dangerousTypeCast",
               "--suppress=noCopyConstructor", "--suppress=noOperatorEq", "--suppress=syntaxError:*/fonts/*",
               "-Ifirmware/src", "firmware/src")


def secrets():
    listed = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT, capture_output=True)
    good = True
    for name in filter(None, listed.stdout.decode().split("\0")):
        path = ROOT / name
        if path.is_file() and path.stat().st_size < 2_000_000 and SECRETS.search(path.read_text("utf-8", "ignore")):
            print(f"  looks like a key or token: {name}")
            good = False
    return good


def size():
    image = ROOT / "firmware" / ".pio" / "build" / "core2" / "firmware.bin"
    if not image.exists():
        return False
    used = image.stat().st_size
    print(f"  firmware is {used / 1e6:.2f} MB of {SIZE_LIMIT / 1e6:.2f} MB allowed")
    return used <= SIZE_LIMIT


def fonts():
    """Each letter of the Chinese, Japanese and Korean words has a picture in the fonts built for it."""
    text = (ROOT / "firmware/src/core/lang.cpp").read_text(encoding="utf-8")
    built = {}
    for line in (ROOT / "firmware/src/ui/fonts/cjk_chars.txt").read_text(encoding="utf-8").splitlines():
        lang, _, chars = line.partition(" ")
        built[lang] = set(chars)
    missing = []
    for row in re.finditer(r'^\s*\{"((?:[^"\\]|\\.)*)", \{(.*)\}\},\s*$', text, re.M):
        strings = re.findall(r'"((?:[^"\\]|\\.)*)"', row.group(2))
        for lang, column in (("zh", 6), ("ja", 7), ("ko", 8)):
            for c in strings[column]:
                if ord(c) >= 0x2E80 and c not in built[lang]:
                    missing.append(f"{lang}: {c} in {row.group(1)!r}")
    if missing:
        print("letters with no picture, run tools/make_fonts.py:", *missing[:10], sep="\n  ")
    return not missing


def authorship():
    """Credit is where people look for it: the notice, the citation, the firmware and the Credits screen."""
    wanted = {"NOTICE": "vilaksh01", "CITATION.cff": "vilaksh01", "README.md": "vilaksh01",
              "firmware/src/core/version.h": "OWLY_SIGNATURE", "firmware/src/apps/settings.cpp": "vilaksh01"}
    missing = [f"{name} has no {word}" for name, word in wanted.items()
               if word not in (ROOT / name).read_text(encoding="utf-8")]
    if missing:
        print("credit is missing (see CONTRIBUTING.md, Credit):", *missing, sep="\n  ")
    return not missing


def headers():
    """Every first-party source file says whose it is and under what licence, so that nobody has to guess and a copy keeps it."""
    skip = ("firmware/src/ui/fonts/", "walls_data.h", "bridge_files.h", "build_info.h", "__pycache__", ".venv", "firmware/sim/build/")
    roots = [("firmware/src", (".cpp", ".h")), ("firmware/test", (".cpp", ".sh")), ("firmware/tools", (".py",)), ("firmware/sim", (".cpp", ".h", ".py")),
             ("bridge", (".py", ".sh")), ("tools", (".py",)), ("test", (".py",))]
    bare = []
    for folder, kinds in roots:
        for path in sorted((ROOT / folder).rglob("*")):
            rel = path.relative_to(ROOT).as_posix()
            if not path.is_file() or path.suffix not in kinds or any(x in rel for x in skip):
                continue
            head = path.read_text(encoding="utf-8", errors="replace")[:400]
            if "SPDX-License-Identifier: Apache-2.0" not in head or "SPDX-FileCopyrightText" not in head:
                bare.append(rel)
    if bare:
        print("files without an SPDX licence and copyright line:", *bare[:20], sep="\n  ")
    return not bare


def web_page():
    """The page Owly serves: its script parses, and every element the script asks for is in the markup."""
    text = (ROOT / "firmware/src/net/web_page.h").read_text(encoding="utf-8")
    html = re.search(r'R"HTML\((.*)\)HTML"', text, re.S).group(1)
    script = re.search(r"<script>(.*)</script>", html, re.S).group(1)
    ids = set(re.findall(r'id="([^"]+)"', html))
    missing = sorted({i for i in re.findall(r'\$\("([^"]+)"\)', script) if i not in ids})
    if missing:
        print("the page script asks for elements that are not there:", *missing, sep="\n  ")
    ok = not missing
    node = shutil.which("node")
    if node:
        import tempfile
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "page.js"
            path.write_text(script, encoding="utf-8")
            done = subprocess.run([node, "--check", str(path)], capture_output=True, text=True)
            if done.returncode:
                print("the page script does not parse:", done.stderr[:300])
            ok &= done.returncode == 0
    else:
        print("skipped: parsing the page script (install Node.js)")
    return ok


def doc_links():
    """Every link between the Markdown pages, and every picture, points at a file that exists."""
    skip = ("firmware/.pio", "firmware/lib", ".venv", "node_modules", ".git/")
    broken = []
    for page in ROOT.rglob("*.md"):
        rel = page.relative_to(ROOT).as_posix()
        if rel.startswith(skip) or any(part in rel for part in skip):
            continue
        text = re.sub(r"```.*?```|`[^`\n]*`", "", page.read_text(encoding="utf-8"), flags=re.S)  # code is not a link
        for target in re.findall(r"\]\(([^)\s]+)", text) + re.findall(r'(?:src|href)="([^"]+)"', text):
            target = target.split("#")[0]
            if not target or target.startswith(("http://", "https://", "mailto:")):
                continue
            if not (page.parent / target).resolve().exists():
                broken.append(f"{rel}: {target}")
    if broken:
        print("links that lead nowhere:", *broken[:20], sep="\n  ")
    return not broken


def lint():
    """Python that would fail when it runs: syntax errors, undefined names, unused imports and variables (see ruff.toml)."""
    ruff = shutil.which("ruff")
    if not ruff:
        print("skipped: python lint (pip install -r tools/requirements.txt)")
        return True
    return run(ruff, "check", "--no-cache", "bridge", "tools", "test", "firmware/tools", "firmware/sim")


def design():
    """design/ is written from the firmware's own colours and grid; it must match them."""
    return run(sys.executable, "tools/design.py", "--check")


def lua_calls():
    """The device, the simulator and the user guide have the same owly.* calls."""
    script = (ROOT / "firmware/src/script/script.cpp").read_text(encoding="utf-8")
    device = set(re.findall(r'\{"(\w+)"', script.split("OWLY[] = {", 1)[1].split("nullptr", 1)[0]))
    calls = (ROOT / "tools/simulate.py").read_text(encoding="utf-8").split("def calls", 1)[1].split("def run(self, path)", 1)[0]
    simulator = set(re.findall(r'^\s+"(\w+)": ', calls, re.M))
    guide = (ROOT / "docs/USER_GUIDE.md").read_text(encoding="utf-8")
    problems = [f"owly.{name} is not in the simulator" for name in sorted(device - simulator)]
    problems += [f"owly.{name} is only in the simulator" for name in sorted(simulator - device)]
    problems += [f"owly.{name} is not in the user guide" for name in sorted(device) if not re.search(rf"\b{name}\(", guide)]
    for problem in problems:
        print("  " + problem)
    return bool(device) and not problems


def run(*command, env=None, cwd=ROOT):
    return subprocess.run(command, cwd=cwd, env=env).returncode == 0


def main():
    quick = "--quick" in sys.argv[1:]
    python = sys.executable
    steps = [("layers", layers), ("no keys or tokens", secrets), ("language fonts", fonts), ("authorship", authorship), ("file headers", headers),
             ("design files", design), ("links in the docs", doc_links), ("python lint", lint),
             ("web page", web_page), ("Lua calls", lua_calls)]
    if shutil.which("sh") and shutil.which("c++"):
        steps.append(("logic tests", lambda: run("sh", "firmware/test/run.sh")))
    steps += [("bridge tests", lambda: run(python, "test/test_bridge.py")),
              ("note sync tests", lambda: run(python, "test/test_notes.py")),
              ("installer", lambda: run(python, "test/test_installer.py")),
              ("install page files", lambda: run(python, "test/test_web_install.py")),
              ("update seals", lambda: run(python, "test/test_sign.py"))]
    try:
        import lupa  # noqa: F401
        examples = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "examples").rglob("*.lua"))
        steps.append(("example programs", lambda: run(python, "tools/simulate.py", "--check", *examples)))
    except ImportError:
        print("skipped: example programs (pip install -r tools/requirements.txt)")
    if not quick:
        pio = shutil.which("pio") or str(Path.home() / ".platformio" / "penv" / "bin" / "pio")
        strict = dict(os.environ, PLATFORMIO_BUILD_SRC_FLAGS="-Werror")
        steps += [("firmware, warnings are errors", lambda: run(pio, "run", "-d", "firmware", "-e", "core2", env=strict)),
                  ("size", size),
                  ("static analysis", lambda: analyse(pio))]
    failed = []
    for name, step in steps:
        print(f"== {name}", flush=True)
        if not step():
            failed.append(name)
    print("== " + ("FAILED: " + ", ".join(failed) if failed else "all passed"))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
