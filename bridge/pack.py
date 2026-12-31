#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Makes the one file people download, owly.py, from the package in owly_bridge/.

    python3 bridge/pack.py owly.py

Python runs a zip archive as a program, and lets it begin with other lines (docs.python.org/3/library/zipapp.html).
Nothing in it depends on the day or the computer, so packing the same commit again gives the same file.
"""

import io
import subprocess
import sys
import zipfile
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent / "owly_bridge"
HEAD = b"""#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# The computer side of Owly, packed into one file: python3 owly.py --help
# To read it: unzip owly.py, or https://github.com/vilaksh01/Owly-Bot/tree/main/bridge/owly_bridge
"""
START = "from owly_bridge.cli import main\n\nmain()\n"


def built():
    """The time of the commit it is made from, by which a bridge knows a newer one. 0 outside a git repository."""
    try:
        said = subprocess.run(
            ["git", "log", "-1", "--format=%ct"], cwd=PACKAGE, capture_output=True, text=True, check=False
        ).stdout.strip()
    except OSError:
        return 0
    return int(said) if said.isdigit() else 0


def packed(when=None):
    """The bytes of owly.py."""
    when = built() if when is None else when
    archive = io.BytesIO()
    archive.write(HEAD)
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as files:
        for path in sorted(PACKAGE.rglob("*.py"), key=lambda path: path.relative_to(PACKAGE).as_posix()):
            text = path.read_text(encoding="utf-8")  # with \n on every system
            if path == PACKAGE / "update.py":
                text = text.replace("\nBUILT = 0 ", f"\nBUILT = {when} ", 1)
            files.writestr(entry("owly_bridge/" + path.relative_to(PACKAGE).as_posix()), text)
        files.writestr(entry("__main__.py"), START)
    return archive.getvalue()


def entry(name):
    info = zipfile.ZipInfo(name)  # dated 1980, not today
    info.compress_type = zipfile.ZIP_DEFLATED
    info.create_system = 3  # says Unix wherever it is made
    info.external_attr = 0o644 << 16
    return info


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    Path(sys.argv[1]).write_bytes(packed())


if __name__ == "__main__":
    main()
