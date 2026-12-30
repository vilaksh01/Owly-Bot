#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Everything a change has to pass, in one command. CI runs this too.

    python3 tools/check.py            all of it (needs PlatformIO)
    python3 tools/check.py --quick    what runs in seconds, without building the firmware

Each check is a function that returns what is wrong, as a list of lines: an empty list is a pass. They do not depend on
each other, so they run side by side.
"""

import argparse
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"
APP_SLOT = 0x640000  # see firmware/platformio.ini
SIZE_LIMIT = APP_SLOT * 9 // 10  # updates need the room, and so does whatever comes next
MOST_WAYS = 25  # through one function
AT_ONCE = 4

# What each layer may include (docs/ARCHITECTURE.md).
MAY_USE = {
    "core": {"core"},
    "hal": {"core", "hal"},
    "net": {"core", "hal", "net"},
    "services": {"core", "hal", "net", "services", "script"},
    "ui": {"core", "hal", "net", "services", "ui"},
    "apps": {"core", "hal", "net", "services", "ui", "apps", "script"},
    "script": {"core", "hal", "net", "script"},
}
# What only hal/ may name: the board's library, its drivers and its pins. The radios are in net/.
HARDWARE = re.compile(
    r"\bM5\.|\bm5::|\blgfx\b|\bfonts::|\bM5(?:Unified|GFX|Canvas)\b|\bSD\.|<(?:SD|SPI|Wire|driver/\w+)\.h>"
    r"|\b(?:[gs]etCpuFrequencyMhz|digital(?:Read|Write)|analog(?:Read|Write)|pinMode|esp_(?:light|deep)_sleep\w*)\b"
)
SECRETS = re.compile(
    r"-----BEGIN [A-Z ]*PRIVATE KEY|sk-ant-[\w-]{20}|AIza[\w-]{30}|gh[pousr]_[A-Za-z0-9]{30}|AKIA[0-9A-Z]{16}"
)
# Written by a program, or somebody else's: no licence line of ours.
GENERATED = (
    "firmware/src/ui/fonts/",
    "firmware/src/ui/walls_data.h",
    "firmware/src/services/bridge_files.h",
    "firmware/src/core/build_info.h",
    "firmware/lib/",
)
CODE = (".cpp", ".h", ".py", ".sh", ".cmd")
CREDIT = {
    "NOTICE": "vilaksh01",
    "CITATION.cff": "vilaksh01",
    "README.md": "vilaksh01",
    "firmware/src/core/version.h": "OWLY_SIGNATURE",
    "firmware/src/apps/settings.cpp": "vilaksh01",
}
# PlatformIO's tool-cppcheck. Pinned, because a newer cppcheck finds new things, and a change would pass on one machine
# and fail on another.
CPPCHECK = "1.22200.0"


def text_of(name):
    return (ROOT / name).read_text(encoding="utf-8")


def ours():
    """Every file that is in the project, or about to be."""
    listed = subprocess.run(
        ["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT, capture_output=True, check=True
    )
    names = sorted(set(filter(None, listed.stdout.decode().split("\0"))))
    return [name for name in names if (ROOT / name).is_file()]


def run(*command, env=None):
    """What a program said, if it failed."""
    done = subprocess.run(command, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if not done.returncode:
        return []
    return done.stdout.decode("utf-8", "replace").splitlines()[-60:] or [f"{command[0]} ended with {done.returncode}"]


# ---- the source
def layers():
    """Each layer uses only those below it."""
    wrong = []
    for path in sorted(SRC.rglob("*")):
        where = path.relative_to(SRC).as_posix()
        may_use = MAY_USE.get(where.split("/")[0])
        if may_use is None or path.suffix not in (".cpp", ".h"):
            continue
        for include, other in re.findall(r'#include "(([a-z_]+)/[^"]+)"', path.read_text(encoding="utf-8")):
            if other in MAY_USE and other not in may_use:
                wrong.append(f"{where} may not include {include}")
    return wrong


def hardware():
    """Only `hal/` talks to the board and the libraries that drive it, so a port changes one folder. No exceptions."""
    wrong = []
    for path in sorted(SRC.rglob("*")):
        name = path.relative_to(ROOT).as_posix()
        if path.suffix not in (".cpp", ".h") or path.is_relative_to(SRC / "hal") or name.startswith(GENERATED):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            found = HARDWARE.search(line.split("//")[0])
            if found:
                wrong.append(f"{name}:{number} uses {found[0].strip()}: ask hal/ for it")
    return wrong


def complexity():
    """No function of the firmware has too many ways through it (a `switch` counts as one). Split it."""
    import lizard

    analyse = lizard.FileAnalyzer(lizard.get_extensions(["modified"]))
    wrong = []
    for path in sorted(SRC.rglob("*.cpp")):
        if "fonts" in path.parts:
            continue
        for function in analyse(str(path)).function_list:
            ways = function.cyclomatic_complexity
            if ways > MOST_WAYS:
                wrong.append(f"{path.relative_to(ROOT)}:{function.start_line} {function.name} has {ways} ways through")
    return wrong


def secrets():
    small = [name for name in ours() if (ROOT / name).stat().st_size < 2_000_000]
    return [
        f"looks like a key or token: {name}"
        for name in small
        if SECRETS.search((ROOT / name).read_text("utf-8", "ignore"))
    ]


def headers():
    """Every source file of ours says whose it is and under what licence, as a comment its language knows."""
    mark = {".py": "#", ".sh": "#", ".cmd": "rem"}
    wrong = []
    for name in ours():
        if not name.endswith(CODE) or name.startswith(GENERATED):
            continue
        start = mark.get(Path(name).suffix, "//")
        top = (ROOT / name).read_text(encoding="utf-8", errors="replace").splitlines()[:6]
        for line in ("SPDX-License-Identifier: Apache-2.0", "SPDX-FileCopyrightText: "):
            if not any(at.startswith(f"{start} {line}") for at in top):
                wrong.append(f"{name} has no line: {start} {line}")
    return wrong


def credit():
    """The creator's name is where people look for it: the notice, the citation, the firmware and its Credits screen."""
    return [
        f"{name} has no {word} (see CONTRIBUTING.md, Credit)"
        for name, word in CREDIT.items()
        if word not in text_of(name)
    ]


def python_lint():
    """One layout, and no code that would fail when it runs or tends to go wrong later (see ruff.toml)."""
    return run("ruff", "check", "--no-cache", "--quiet", ".") + run("ruff", "format", "--no-cache", "--check", ".")


def shell_lint():
    return run("shellcheck", *[name for name in ours() if name.endswith(".sh")])


# ---- what has to agree with something else
def fonts():
    """Each letter of the Chinese, Japanese and Korean words has a picture in the fonts built for it."""
    built = {
        lang: set(letters)
        for lang, _, letters in (
            line.partition(" ") for line in text_of("firmware/src/ui/fonts/cjk_chars.txt").splitlines()
        )
    }
    wrong = []
    for word, row in re.findall(
        r'^\s*\{"((?:[^"\\]|\\.)*)", \{(.*)\}\},\s*$', text_of("firmware/src/core/lang.cpp"), re.M
    ):
        strings = re.findall(r'"((?:[^"\\]|\\.)*)"', row)
        for lang, column in (("zh", 6), ("ja", 7), ("ko", 8)):
            lost = {letter for letter in strings[column] if ord(letter) >= 0x2E80} - built[lang]
            wrong += [
                f"{lang}: {letter} in {word!r} has no picture: run tools/make_fonts.py" for letter in sorted(lost)
            ]
    return wrong


def design_files():
    """design/ is written from the firmware's own colours and grid."""
    return run(sys.executable, "tools/design.py", "--check")


def web_page():
    """The page Owly serves: its script parses, and every element the script asks for is in the markup."""
    html = re.search(r'R"HTML\((.*)\)HTML"', text_of("firmware/src/services/web_page.h"), re.S)[1]
    script = re.search(r"<script>(.*)</script>", html, re.S)[1]
    lost = set(re.findall(r'\$\("([^"]+)"\)', script)) - set(re.findall(r'id="([^"]+)"', html))
    wrong = [f"the script asks for an element that is not there: {name}" for name in sorted(lost)]
    if shutil.which("node"):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "page.js"
            path.write_text(script, encoding="utf-8")
            wrong += run("node", "--check", str(path))
    return wrong


def lua_calls():
    """The device, the simulator and the user guide have the same owly.* calls."""
    table = text_of("firmware/src/script/script.cpp").split("OWLY[] = {", 1)[1].split("nullptr", 1)[0]
    calls = text_of("tools/simulate.py").split("def calls", 1)[1].split("def run(self, path)", 1)[0]
    device, simulator = set(re.findall(r'\{"(\w+)"', table)), set(re.findall(r'^\s+"(\w+)": ', calls, re.M))
    guide = text_of("docs/USER_GUIDE.md")
    wrong = [f"owly.{name} is not in the simulator" for name in sorted(device - simulator)]
    wrong += [f"owly.{name} is only in the simulator" for name in sorted(simulator - device)]
    wrong += [
        f"owly.{name} is not in the user guide" for name in sorted(device) if not re.search(rf"\b{name}\(", guide)
    ]
    return wrong if device else ["no owly.* calls were found in script.cpp"]


def doc_links():
    """Every link between the Markdown pages, and every picture, points at a file that exists."""
    wrong = []
    for name in ours():
        if not name.endswith(".md") or name.startswith("firmware/lib/"):
            continue
        text = re.sub(r"```.*?```|`[^`\n]*`", "", text_of(name), flags=re.S)  # code is not a link
        for target in re.findall(r"\]\(([^)\s]+)", text) + re.findall(r'(?:src|href)="([^"]+)"', text):
            target = target.split("#")[0]
            if (
                target
                and not target.startswith(("http://", "https://", "mailto:"))
                and not (ROOT / name).parent.joinpath(target).exists()
            ):
                wrong.append(f"{name}: {target}")
    return wrong


# ---- tests
def logic_tests():
    return run("sh", "firmware/test/run.sh")


def python_tests():
    return run(sys.executable, "-m", "unittest", "discover", "-b", "-s", "test")


def example_apps():
    return run(
        sys.executable,
        "tools/simulate.py",
        "--check",
        *[name for name in ours() if name.endswith(".lua") and name.startswith("examples/")],
    )


# ---- the firmware
def pio():
    return shutil.which("pio") or str(Path.home() / ".platformio" / "penv" / "bin" / "pio")


def calls_upwards(built):
    """What the compiled files of a layer use from one above it. An #include does not show a function that a low layer
    declares and a high one supplies."""
    tools = Path.home() / ".platformio/packages/toolchain-xtensa-esp32/bin"
    nm = shutil.which("xtensa-esp32-elf-nm", path=str(tools))
    if not nm:
        return ["the compiler's nm is missing, so the calls between layers were not checked"]
    names = [path.relative_to(SRC).as_posix() for path in sorted(SRC.rglob("*.cpp"))]
    listed = subprocess.run([nm, "-A", "-C", *[f"{name}.o" for name in names]], cwd=built, capture_output=True)
    made, used = {}, []
    for line in listed.stdout.decode("utf-8", "replace").splitlines():
        found = re.match(r"(.+?)\.o:\s*(?:[0-9a-f]+)?\s+([A-Za-z]) (.+)", line)
        if found and found[2] == "U":
            used.append((found[1], found[3]))
        elif found and found[2] in "TDBR":
            made[found[3]] = found[1]
    if not made or listed.returncode:
        return ["the compiled files could not be read", *listed.stderr.decode("utf-8", "replace").splitlines()[:5]]
    return [
        f"{name} may not use {symbol}, which is in {made[symbol]}"
        for name, symbol in used
        if symbol in made
        and name.split("/")[0] in MAY_USE
        and made[symbol].split("/")[0] not in MAY_USE[name.split("/")[0]]
    ]


def firmware():
    """It builds without a warning, calls nothing upwards, and leaves room in its slot."""
    wrong = run(
        pio(), "run", "-d", "firmware", "-e", "core2", env={**os.environ, "PLATFORMIO_BUILD_SRC_FLAGS": "-Werror"}
    )
    if wrong:
        return wrong
    wrong = calls_upwards(ROOT / "firmware/.pio/build/core2/src")
    if wrong:
        return wrong
    used = (ROOT / "firmware/.pio/build/core2/firmware.bin").stat().st_size
    print(f"   the firmware is {used / 1e6:.2f} MB of {SIZE_LIMIT / 1e6:.2f} MB allowed")
    return [] if used <= SIZE_LIMIT else [f"the firmware is too big: {used} bytes of {SIZE_LIMIT}"]


def static_analysis():
    # Our code only. Given the libraries' headers, cppcheck fails inside one and then silently skips every file with it.
    folder = Path.home() / ".platformio" / "packages" / "tool-cppcheck"
    try:
        installed = json.loads((folder / "package.json").read_text(encoding="utf-8"))["version"]
    except (OSError, ValueError, KeyError):
        installed = None
    if installed != CPPCHECK:
        wrong = run(pio(), "pkg", "install", "-g", "-t", f"platformio/tool-cppcheck@{CPPCHECK}")
        if wrong:
            return wrong
    return run(
        str(folder / ("cppcheck.exe" if os.name == "nt" else "cppcheck")),
        "--quiet",
        "--error-exitcode=1",
        "--enable=warning,performance,portability",
        "--language=c++",
        "--std=c++17",
        "--inline-suppr",
        "--suppress=missingInclude",
        "--suppress=missingIncludeSystem",
        "--suppress=unknownMacro",
        # These fire on plain structs, hardware casts and the generated fonts.
        "--suppress=uninitMemberVarNoCtor",
        "--suppress=dangerousTypeCast",
        "--suppress=noCopyConstructor",
        "--suppress=noOperatorEq",
        "--suppress=syntaxError:*/fonts/*",
        "-Ifirmware/src",
        "firmware/src",
    )


# Each with the program it cannot run without. CI has them all (OWLY_ALL_CHECKS), and there a missing one is a failure.
QUICK = (
    (layers, None),
    (hardware, None),
    (secrets, "git"),
    (headers, "git"),
    (credit, None),
    (python_lint, "ruff"),
    (complexity, "lizard"),
    (shell_lint, "shellcheck"),
    (fonts, None),
    (design_files, None),
    (web_page, None),
    (lua_calls, None),
    (doc_links, "git"),
    (logic_tests, "c++"),
    (python_tests, None),
    (example_apps, "lupa"),
)
SLOW = ((firmware, None), (static_analysis, None))


def there(need):
    return need is None or shutil.which(need) or (need in ("lupa", "lizard") and importlib.util.find_spec(need))


def carry_out(check, need):
    """(name, what is wrong), printed as soon as it is known."""
    name, began = check.__name__.replace("_", " "), time.time()
    if not there(need):
        if os.environ.get("OWLY_ALL_CHECKS"):
            return name, [f"{need} is missing"]
        print(f"-- {name}: skipped, it needs {need} (pip install -r tools/requirements.txt)", flush=True)
        return name, []
    wrong = check()
    print("\n   ".join([f"{'FAILED' if wrong else 'ok'} {name} ({time.time() - began:.1f} s)", *wrong]), flush=True)
    return name, wrong


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("--quick", action="store_true", help="without building the firmware")
    checks = QUICK if args.parse_args().quick else SLOW + QUICK
    with ThreadPoolExecutor(AT_ONCE) as pool:
        done = list(pool.map(lambda check: carry_out(*check), checks))
    failed = [name for name, wrong in done if wrong]
    print("FAILED: " + ", ".join(failed) if failed else "all passed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
