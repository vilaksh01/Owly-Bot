#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Puts the seal on an update, so an Owly running an official release accepts it. Needs the openssl command.

python3 tools/sign_firmware.py firmware.bin            the key is the text in OWLY_SIGNING_KEY, or the file it names
python3 tools/sign_firmware.py --check firmware.bin    is it sealed with the key in core/update/release_key.h?
python3 tools/sign_firmware.py --bridge owly.py        writes owly.py.signed, by which a bridge knows its update
python3 tools/sign_firmware.py --public                prints the public half of your key, for core/update/release_key.h
"""

import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "bridge"))
import pack
from owly_bridge import update

MARK = b"OWLYSIG1"  # firmware/src/core/update/update_seal.cpp
SIZE = len(MARK) + 64
KEY = Path(__file__).resolve().parent.parent / "firmware" / "src/core/update/release_key.h"
# How a P-256 public key begins in the form openssl reads.
HEAD = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d03010703420004")


def openssl(*args, data=None):
    done = subprocess.run(["openssl", *args], input=data, capture_output=True, check=False)
    if done.returncode:
        raise ValueError("openssl: " + done.stderr.decode(errors="replace").strip())
    return done.stdout


def private_key():
    """The text of the private key. It is only ever handed to openssl, on its standard input."""
    given = os.environ.get("OWLY_SIGNING_KEY", "")
    if "PRIVATE KEY" in given:
        return given.strip().encode() + b"\n"
    if given and Path(given).expanduser().is_file():
        return Path(given).expanduser().read_bytes()
    raise ValueError("no key: set OWLY_SIGNING_KEY")


def public_of(key):
    return openssl("ec", "-pubout", "-outform", "DER", data=key)[-64:]


def release_key():
    body = KEY.read_text(encoding="utf-8").split("{", 1)[1]
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", body))


def number(der, at):
    """One whole number of a DER signature, as 32 bytes, and where the next begins."""
    size = der[at + 1]
    return int.from_bytes(der[at + 2 : at + 2 + size], "big").to_bytes(32, "big"), at + 2 + size


def der_of(raw):
    out = b""
    for part in (raw[:32], raw[32:]):
        digits = part.lstrip(b"\0") or b"\0"
        if digits[0] & 0x80:  # it would read as a negative number
            digits = b"\0" + digits
        out += bytes([2, len(digits)]) + digits
    return bytes([0x30, len(out)]) + out


def program_of(image):
    """The image without a seal, and the signature or None."""
    if len(image) > SIZE and image[-SIZE:-64] == MARK:
        return image[:-SIZE], image[-64:]
    return image, None


def signature_of(data, key):
    """The 64 bytes, r then s."""
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "program"
        path.write_bytes(data)
        der = openssl("dgst", "-sha256", "-sign", "/dev/stdin", str(path), data=key)
    r, after = number(der, 2)
    s, _ = number(der, after)
    return r + s


def seal(image, key):
    program, _ = program_of(image)
    return program + MARK + signature_of(program, key)


def bridge_note(file, built, key):
    """The signed lines that go beside owly.py: what a bridge reads is in bridge/owly_bridge/update.py."""
    note = update.note_of(built, file)
    return note + signature_of(note.encode(), key).hex() + "\n"


def sealed_by(image, public):
    program, signature = program_of(image)
    if not signature:
        return False
    with tempfile.TemporaryDirectory() as made:
        folder = Path(made)
        for name, data in (("program", program), ("signature", der_of(signature)), ("key", HEAD + public)):
            (folder / name).write_bytes(data)
        files = ["-verify", folder / "key", "-keyform", "DER", "-signature", folder / "signature", folder / "program"]
        done = subprocess.run(["openssl", "dgst", "-sha256", *files], capture_output=True, check=False)
    return done.returncode == 0


def main(args):
    if args == ["--public"]:
        public = public_of(private_key())
        for i in range(0, 64, 16):
            print("    " + ", ".join(f"0x{x:02X}" for x in public[i : i + 16]) + ("," if i < 48 else "};"))
    elif len(args) == 2 and args[0] == "--check":
        if not sealed_by(Path(args[1]).read_bytes(), release_key()):
            sys.exit(f"{args[1]} is not sealed with the release key")
        print(f"{args[1]} is sealed with the release key")
    elif len(args) == 2 and args[0] == "--bridge":
        key, path = private_key(), Path(args[1])
        note = bridge_note(path.read_bytes(), pack.built(), key)
        update.read_note(note)  # raises if it would be turned down
        path.with_name(path.name + ".signed").write_text(note, encoding="ascii")
        print(note, end="")
    elif len(args) == 1 and not args[0].startswith("-"):
        key, path = private_key(), Path(args[0])
        if public_of(key) != release_key():
            sys.exit("that key does not belong to core/update/release_key.h: no Owly would accept the update")
        image = seal(path.read_bytes(), key)
        if not sealed_by(image, release_key()):
            sys.exit("the seal does not check out")
        path.write_bytes(image)
        print(f"sealed {path}")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except ValueError as problem:
        sys.exit(str(problem))
