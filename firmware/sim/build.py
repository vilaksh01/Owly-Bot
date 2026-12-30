#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Builds the emulator: Owly's own firmware as a program on this computer, its screen shown in a browser.

    python3 firmware/sim/build.py --run        then open http://127.0.0.1:8765
    python3 firmware/sim/build.py --fuzz       the same firmware for test/fuzz/run.py, with memory checks

Needs a C++ compiler, SDL2 (brew install sdl2, apt install libsdl2-dev) and the firmware's libraries, which
`pio run -d firmware -t envdump` fetches. Built on macOS and Linux.
"""

import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SIM = Path(__file__).resolve().parent
FIRMWARE = SIM.parent
LIBS = FIRMWARE / ".pio/libdeps/core2"
BUILD = SIM / "build"
# What talks to a radio or a chip; hardware.cpp stands in for all of it.
REPLACED = {
    "hal/power.cpp",
    "hal/board.cpp",
    "hal/beat.cpp",
    "hal/recorder.cpp",
    "hal/volumes.cpp",
    "hal/ota.cpp",
    "hal/lv_memory.cpp",
    "hal/lamps.cpp",
    "services/play.cpp",
    "services/web.cpp",
    "services/switch_off.cpp",
}


def fuzzer():
    """How to link libFuzzer. Apple's compiler comes without it, and the memory checks of Homebrew's hang on
    macOS 27, so on a Mac it is Apple's compiler with Homebrew's library."""
    if sys.platform != "darwin":
        return "-fsanitize=fuzzer"
    for prefix in ("/opt/homebrew/opt/llvm", "/usr/local/opt/llvm"):
        for library in Path(prefix).glob("lib/clang/*/lib/darwin/libclang_rt.fuzzer_osx.a"):
            return str(library)
    sys.exit("libFuzzer is missing: brew install llvm")


CHECKS = [
    "-fsanitize=address,undefined,float-cast-overflow",
    "-fno-sanitize=alignment,vptr",
    "-fno-sanitize-recover=undefined",
]


def sources():
    own = [
        p
        for p in (FIRMWARE / "src").rglob("*.c*")
        if p.relative_to(FIRMWARE / "src").as_posix() not in REPLACED and "src/net/" not in p.as_posix()
    ]
    libraries = [
        p
        for folder in ("M5GFX/src", "M5Unified/src", "lvgl/src")
        for p in (LIBS / folder).rglob("*")
        if p.suffix in (".c", ".cpp")
    ]
    lua = [p for p in (FIRMWARE / "lib/lua").rglob("*") if p.suffix in (".c", ".cpp")]
    return own + libraries + lua + list(SIM.glob("*.cpp"))


def build(folder, fuzz=False):
    """Compile what has changed into the folder, and link it. The program made."""
    if not LIBS.exists() or not (FIRMWARE / "src/ui/walls_data.h").exists():
        sys.exit("the libraries and the files made from assets are missing: pio run -d firmware -t envdump")
    if not shutil.which("sdl2-config"):
        sys.exit("SDL2 is missing")
    sdl = subprocess.check_output(["sdl2-config", "--cflags"], text=True).split()
    sdl_libs = subprocess.check_output(["sdl2-config", "--libs"], text=True).split()
    prefix = subprocess.check_output(["sdl2-config", "--prefix"], text=True).strip()
    include = [
        SIM / "shim",
        FIRMWARE / "src",
        FIRMWARE / "include",
        FIRMWARE / "lib/lua",
        LIBS / "M5GFX/src",
        LIBS / "M5Unified/src",
        LIBS / "ArduinoJson/src",
        LIBS / "lvgl",
        LIBS / "lvgl/include",
    ]
    flags = [
        "-O1",
        "-w",
        "-DLV_CONF_INCLUDE_SIMPLE",
        "-DARDUINOJSON_ENABLE_ARDUINO_STRING=1",
        "-DM5GFX_BOARD=board_M5StackCore2",
        f"-I{prefix}/include",
        *sdl,
        *[f"-I{p}" for p in include],
    ]
    folder.mkdir(exist_ok=True)
    if fuzz:
        flags += ["-g", "-DOWLY_FUZZ", *CHECKS]
    # A changed header rebuilds everything: simpler than tracking who includes what.
    headers = max(p.stat().st_mtime for folder in (FIRMWARE / "src", SIM) for p in folder.rglob("*.h"))

    def compile_one(source):
        out = folder / (source.relative_to(FIRMWARE).as_posix().replace("/", "_").lstrip("._") + ".o")
        if out.exists() and out.stat().st_mtime > max(source.stat().st_mtime, headers):
            return out, ""
        ours = ["-include", "Arduino.h", "-include", "bus.h"] if LIBS not in source.parents else []
        command = ["clang", *flags] if source.suffix == ".c" else ["clang++", "-std=c++17", *flags, *ours]
        if fuzz and LIBS not in source.parents:
            command.append("-fsanitize=fuzzer-no-link")  # new inputs are kept for what they reach in our own code
        done = subprocess.run([*command, "-c", str(source), "-o", str(out)], capture_output=True, text=True)
        return out, done.stderr

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        results = list(pool.map(compile_one, sources() + (list((SIM / "fuzz").glob("*.cpp")) if fuzz else [])))
    errors = [e for _, e in results if "error" in e]
    if errors:
        sys.exit("\n".join(errors)[:9000])
    emoji = folder / "emoji.s"
    start, end = "_binary_assets_emoji_bin_start", "_binary_assets_emoji_bin_end"  # the names the firmware asks for
    emoji.write_text(
        "".join(
            [
                ".data\n",
                f".global {start}\n",
                f".global {end}\n",
                f"{start}:\n",
                f'.incbin "{FIRMWARE / "assets/emoji.bin"}"\n',
                f"{end}:\n",
            ]
        )
    )
    subprocess.run(["clang", "-c", str(emoji), "-o", str(folder / "emoji.o")], check=True)
    program = folder / ("owly-fuzz" if fuzz else "owly-sim")
    objects = [*[str(o) for o, _ in results], str(folder / "emoji.o")]
    checks = [fuzzer(), *CHECKS] if fuzz else []
    link = subprocess.run(
        ["clang++", *objects, *checks, *sdl_libs, "-pthread", "-o", str(program)],
        capture_output=True,
        text=True,
    )
    if link.returncode:
        sys.exit("\n".join(line for line in link.stderr.splitlines() if not line.startswith("ld: warning"))[:3000])
    print("built", program.relative_to(FIRMWARE.parent))
    return program


def main():
    if "--fuzz" in sys.argv:
        build(SIM / "build-fuzz", fuzz=True)
        return
    program = build(BUILD)
    if "--run" in sys.argv:
        card = BUILD / "card"
        apps = card / "owly/apps"
        if not apps.exists():
            apps.mkdir(parents=True)
            for app in (FIRMWARE.parent / "examples").glob("*.lua"):
                shutil.copy(app, apps)
        os.execve(
            program, [str(program)], {**os.environ, "OWLY_SIM_CARD": str(card), "OWLY_SIM_CASE": str(SIM / "case.bin")}
        )


if __name__ == "__main__":
    main()
