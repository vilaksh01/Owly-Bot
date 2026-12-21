#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Everything a change has to pass, in one command. CI runs this too.

    python3 tools/check.py            all of it (needs PlatformIO)
    python3 tools/check.py --quick    what runs in seconds, without building the firmware
"""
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


def analyse(pio):
    # Our code only. Given the libraries' headers, cppcheck fails inside one and then silently skips
    # every file that includes it.
    tool = Path.home() / ".platformio" / "packages" / "tool-cppcheck" / "cppcheck"
    if not tool.exists() and not run(pio, "pkg", "install", "-g", "-t", "platformio/tool-cppcheck"):
        return False
    return run(str(tool.with_suffix(".exe") if os.name == "nt" else tool), "--quiet", "--error-exitcode=1",
               "--enable=warning,performance,portability", "--language=c++", "--std=c++17", "--inline-suppr",
               "--suppress=missingInclude", "--suppress=missingIncludeSystem", "--suppress=unknownMacro",
               # Style checks that cppcheck 2.2x added: the 2.11 we developed against has no such check, and
               # they fire on plain structs, hardware casts and the generated font files.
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


def run(*command, env=None, cwd=ROOT):
    return subprocess.run(command, cwd=cwd, env=env).returncode == 0


def main():
    quick = "--quick" in sys.argv[1:]
    python = sys.executable
    steps = [("layers", layers), ("no keys or tokens", secrets)]
    if shutil.which("sh") and shutil.which("c++"):
        steps.append(("logic tests", lambda: run("sh", "firmware/test/run.sh")))
    steps += [("bridge tests", lambda: run(python, "test/test_bridge.py")),
              ("note sync tests", lambda: run(python, "test/test_notes.py")),
              ("installer", lambda: run(python, "test/test_installer.py"))]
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
