# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Sealing an update: with a key made here, never the real one."""
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import sign_firmware as sign  # noqa: E402

if os.name == "nt" or not shutil.which("openssl"):
    print("skipped: seal checks (needs openssl on a Mac or Linux)")
    sys.exit(0)


def new_key():
    return subprocess.run(["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout"], capture_output=True, check=True).stdout


key, other = new_key(), new_key()
public = sign.public_of(key)
program = bytes(range(256)) * 40
for _ in range(12):  # signatures differ each time, and some have numbers shorter than 32 bytes
    sealed = sign.seal(program, key)
    assert len(sealed) == len(program) + sign.SIZE and sealed.startswith(program)
    assert sign.sealed_by(sealed, public)
assert sign.program_of(sign.seal(sealed, key))[0] == program, "sealing twice leaves one seal"
assert not sign.sealed_by(program, public), "no seal"
assert not sign.sealed_by(sealed, sign.public_of(other)), "someone else's key"
for at in (0, len(program) - 1, len(program) + 8, len(sealed) - 1):
    changed = bytearray(sealed)
    changed[at] ^= 1
    assert not sign.sealed_by(bytes(changed), public), f"byte {at} changed"
for raw in (b"\0" * 31 + b"\x01" + b"\xff" * 32, b"\x80" + b"\0" * 63):
    der = sign.der_of(raw)
    r, after = sign.number(der, 2)
    assert r + sign.number(der, after)[0] == raw, "signature numbers survive both ways"
assert len(sign.release_key()) == 64
print("seal checks passed")
