# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The install page's files: every byte lands where the full image has it, and the settings are left alone."""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from web_install import manifest, split  # noqa: E402


def image(settings=(0x9000, 0x5000)):
    full = bytearray(b"\xff" * 0x20000)
    full[0x1000] = full[0x10000] = 0xE9
    full[0x8000:0x8020] = struct.pack("<2sBBII16sI", b"\xaa\x50", 1, 2, *settings, b"nvs", 0)
    full[0xE000:0xE004] = b"\x01\x00\x00\x00"
    full[-1] = 0x42
    return bytes(full)


def refused(full):
    try:
        split(full)
    except ValueError:
        return True
    return False


full = image()
pieces = split(full)
written = bytearray(b"\x00" * len(full))
for part in manifest("1.1.0")["builds"][0]["parts"]:
    data = pieces[part["path"]]
    written[part["offset"]: part["offset"] + len(data)] = data
assert written[0x9000:0xE000] == b"\x00" * 0x5000, "the settings were written over"
assert written[0x1000:0x9000] == full[0x1000:0x9000] and written[0xE000:] == full[0xE000:]
assert refused(b"\xff" * 0x20000), "an empty image was taken"
assert refused(image((0xD000, 0x2000))), "settings under another piece were not noticed"
print("web install checks passed")
