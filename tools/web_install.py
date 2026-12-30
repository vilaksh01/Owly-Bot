#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Turns a release's owly-core2-full.bin into what the install page (docs/install) writes to a Core2.

    python3 tools/web_install.py owly-core2-full.bin 1.1.0 OUT

The full image also covers the place settings are kept, so writing it whole would forget them. Its pieces are written
apart, around that place, and an Owly that is installed again keeps its settings and pairings.
"""

import json
import struct
import sys
from pathlib import Path

# Name, first byte, and where it ends (None: the rest). Between the last two lie the settings, at 0x9000.
PIECES = (
    ("bootloader.bin", 0x1000, 0x8000),
    ("partitions.bin", 0x8000, 0x9000),
    ("boot_app0.bin", 0xE000, 0x10000),
    ("owly.bin", 0x10000, None),
)
IMAGE, TABLE = 0xE9, b"\xaa\x50"  # how a program and a partition table begin


def settings_place(table):
    """Where the partition table says the settings are: first byte and end."""
    for at in range(0, len(table), 32):
        magic, kind, sub, offset, size = struct.unpack_from("<2sBBII", table, at)
        if magic != TABLE:
            break
        if (kind, sub) == (1, 2):
            return offset, offset + size
    return None


def split(full):
    pieces = {name: full[start:end] for name, start, end in PIECES}
    if pieces["bootloader.bin"][:1] != bytes([IMAGE]) or pieces["owly.bin"][:1] != bytes([IMAGE]):
        raise ValueError("this is not a full Owly image")
    place = settings_place(pieces["partitions.bin"])
    if not place:
        raise ValueError("no place for settings in the partition table")
    for name, start, _ in PIECES:
        if start < place[1] and start + len(pieces[name]) > place[0]:
            raise ValueError(f"{name} would be written over the settings")
    return pieces


def manifest(version):
    parts = [{"path": name, "offset": start} for name, start, _ in PIECES]
    return {
        "name": "Owly",
        "version": version,
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32", "parts": parts}],
    }


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    full, version, out = Path(sys.argv[1]).read_bytes(), sys.argv[2].lstrip("v"), Path(sys.argv[3])
    pieces = split(full)
    out.mkdir(parents=True, exist_ok=True)
    for name, data in pieces.items():
        (out / name).write_bytes(data)
    (out / "manifest.json").write_text(json.dumps(manifest(version), indent=2) + "\n", encoding="utf-8")
    print("wrote", *pieces, "manifest.json")


if __name__ == "__main__":
    main()
