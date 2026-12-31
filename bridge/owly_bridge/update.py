# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The bridge keeps itself up to date: `owly.py update`, and once a day by itself.

The project's release has owly.py and, beside it, a few signed lines: when it was built, and its checksum. Nothing is
installed unless the signature is good and the build is newer, so neither a changed file nor an old one given out
again gets in. Only the packed owly.py does this: a copy of the repository is for git to update.
"""

import hashlib
import http.client
import os
import subprocess
import sys
import urllib.request
from pathlib import Path

from owly_bridge.client import daemon_up, to_daemon
from owly_bridge.system import program

RELEASE = "https://github.com/vilaksh01/Owly-Bot/releases/latest/download"
OFF_FILE = Path(os.environ.get("OWLY_UPDATE_OFF", Path.home() / ".owly" / "no-updates"))
TITLE = "owly-bridge 1"
MOST = 4 << 20  # bytes; owly.py is about 72 KB
BUILT = 0  # when this one was: seconds since 1970, put here by pack.py

# The public half of the key that signs releases, as in firmware/src/core/update/release_key.h.
RELEASE_KEY = (
    0x17BA58550C7BC879DF5408CAF6E605EBEA83B0B472210060554060A26F32AF7F,
    0x228481F01008E5A0ED3FCDAA953FBADC7181A9F1A5A535FD7EF529E9067B596C,
)

# ---- ECDSA on the curve P-256 (FIPS 186), as Python has none. Only for checking: it holds no secret to leak. ----
P = 0xFFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF
N = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551
B = 0x5AC635D8AA3A93E7B3EBBD55769886BC651D06B0CC53B0F63BCE3C3E27D2604B
G = (
    0x6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296,
    0x4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5,
)


def add(a, b):
    """Two points of the curve; None is the one at infinity."""
    if a is None or b is None:
        return a or b
    if a[0] == b[0]:
        if (a[1] + b[1]) % P == 0:
            return None
        slope = 3 * (a[0] * a[0] - 1) * pow(2 * a[1], -1, P)
    else:
        slope = (b[1] - a[1]) * pow(b[0] - a[0], -1, P)
    x = (slope * slope - a[0] - b[0]) % P
    return x, (slope * (a[0] - x) - a[1]) % P


def times(n, point):
    total = None
    while n:
        if n & 1:
            total = add(total, point)
        point = add(point, point)
        n >>= 1
    return total


def signed_by(key, data, signature):
    """Whether these 64 bytes are the signature of the data by the owner of the key."""
    r, s = int.from_bytes(signature[:32], "big"), int.from_bytes(signature[32:], "big")
    x, y = key
    if len(signature) != 64 or not (0 < r < N and 0 < s < N) or (y * y - x * x * x + 3 * x - B) % P:
        return False
    digest = int.from_bytes(hashlib.sha256(data).digest(), "big")
    back = pow(s, -1, N)
    point = add(times(digest * back % N, G), times(r * back % N, key))
    return point is not None and point[0] % N == r


# ---- the update ----
def note_of(built, file):
    """What is signed: when it was built, and which file it is."""
    return f"{TITLE}\nbuilt {built}\nsha256 {hashlib.sha256(file).hexdigest()}\n"


def read_note(text, key=RELEASE_KEY):
    """(built, sha256) from the signed lines. ValueError if they are not the project's."""
    lines = text.split("\n")
    signed, signature = "\n".join(lines[:3]) + "\n", bytes.fromhex(lines[3] if len(lines) > 3 else "")
    if not signed_by(key, signed.encode(), signature):
        raise ValueError("the update is not signed by the project, so it was not installed")
    built, digest = lines[1].split(" "), lines[2].split(" ")
    if lines[0] != TITLE or built[0] != "built" or digest[0] != "sha256":
        raise ValueError("this bridge cannot read the update: install it again by hand")
    return int(built[1]), digest[1]


def fetch(name):
    address = os.environ.get("OWLY_RELEASE_URL", RELEASE) + "/" + name
    request = urllib.request.Request(address, headers={"User-Agent": "owly-bridge"})
    try:
        with urllib.request.urlopen(request, timeout=20) as reply:
            return reply.read(MOST)
    except http.client.HTTPException as error:  # not an OSError: a reply that is not HTTP
        raise OSError(f"no proper answer from {address}") from error


def packed():
    """The one file this runs from, or None in a copy of the repository."""
    file = program()
    return file if not (file.parent / "owly_bridge").is_dir() else None


def starts(file):
    """Whether everything it needs to keep running loads, tried in a Python of its own."""
    load = "import sys; sys.path.insert(0, sys.argv[1]); import owly_bridge.service.daemon, owly_bridge.cli"
    done = subprocess.run([sys.executable, "-c", load, str(file)], capture_output=True, timeout=60, check=False)
    return done.returncode == 0


def update():
    """Install the newest bridge in place of this one. True if there was one; OSError or ValueError if it went wrong."""
    file = packed()
    if not file:
        raise ValueError("this is a copy of the repository: update it with git pull")
    built, digest = read_note(fetch("owly.py.signed").decode("ascii", "replace"))
    if built <= BUILT:
        return False
    new = fetch("owly.py")
    if hashlib.sha256(new).hexdigest() != digest:
        raise ValueError("the download does not match its checksum, so it was not installed")
    draft = file.with_name("owly.new.py")
    try:
        draft.write_bytes(new)
        if not starts(draft):
            raise ValueError("the new bridge does not start on this computer, so the one you have stays")
        os.replace(draft, file)
    except subprocess.TimeoutExpired:
        raise ValueError("the new bridge took too long to start, so the one you have stays") from None
    finally:
        draft.unlink(missing_ok=True)
    return True


def allowed():
    return packed() is not None and not OFF_FILE.exists()


def start_again():
    """In place of this process, once it has let go of the port and of Owly."""
    command = [sys.executable, "-u", *sys.argv]
    if os.name == "nt":  # its exec loses the quotes round a path with spaces
        subprocess.Popen(command, close_fds=True)
        sys.exit(0)
    os.execv(sys.executable, command)


def run_update(args):
    if args.off or args.on:
        if args.off:
            OFF_FILE.parent.mkdir(parents=True, exist_ok=True)
            OFF_FILE.touch()
        else:
            OFF_FILE.unlink(missing_ok=True)
        print(
            "The bridge " + ("stays as it is until you run: owly.py update" if args.off else "keeps itself up to date.")
        )
        return
    if daemon_up():  # the one that runs has to start again, so it does the work
        reply = to_daemon({"cmd": "update"}, wait=90)
        if reply is None or "said" not in reply:
            sys.exit("The bridge that is running did not answer. Install it again by hand.")
        print(reply["said"])
        return
    try:
        print("Updated." if update() else "This is the newest bridge.")
    except (OSError, ValueError) as error:
        sys.exit(f"Not updated: {error}")
