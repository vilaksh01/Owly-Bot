# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The Mac and Linux installer, fetching from a release on this machine. Run: python test/test_installer.py"""
import functools
import hashlib
import http.server
import os
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

BRIDGE = Path(__file__).resolve().parent.parent / "bridge"
STAND_IN = """#!/bin/sh
# Makes a virtual environment whose python only prints what it was asked to do.
if [ "$1" = -m ] && [ "$2" = venv ]; then
  mkdir -p "$3/bin"; printf '#!/bin/sh\\necho "py $*"\\n' > "$3/bin/python"; chmod +x "$3/bin/python"
fi
"""
failed = []


def install(root, release):
    home = root / "home"
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir()
    # Piped in, as `curl ... | sh` does, and with no terminal to ask anything on.
    done = subprocess.run(
        ["sh"], input=(BRIDGE / "install-mac-linux.sh").read_bytes(), cwd=root, capture_output=True,
        env=dict(os.environ, HOME=str(home), PATH=f"{root / 'bin'}:{os.environ['PATH']}",
                 OWLY_RELEASE_URL=release), start_new_session=True)
    return done, home / ".owly" / "bridge" / "owly.py"


def check(name, good):
    if not good:
        failed.append(name)
        print("FAIL", name)


def main():
    if not shutil.which("sh") or not shutil.which("curl"):
        print("skipped: installer (needs sh and curl)")
        return 0
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        (root / "bin").mkdir()
        (root / "bin" / "python3").write_text(STAND_IN)
        (root / "bin" / "python3").chmod(0o755)
        release = root / "release"
        release.mkdir()
        program = (BRIDGE / "owly.py").read_bytes()
        (release / "owly.py").write_bytes(program)
        (release / "owly.py.sha256").write_text(hashlib.sha256(program).hexdigest() + "  owly.py\n")
        class Quiet(http.server.SimpleHTTPRequestHandler):
            def log_message(self, *args):
                pass

        handler = functools.partial(Quiet, directory=str(release))
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f"http://127.0.0.1:{server.server_port}"

        done, installed = install(root, url)
        check("installs from the release", done.returncode == 0 and installed.read_bytes() == program)
        check("starts the bridge when nothing is asked", b"owly.py run" in done.stdout)

        (release / "owly.py").write_bytes(program + b"\n# changed\n")
        done, installed = install(root, url)
        check("refuses a download that does not match", done.returncode != 0 and not installed.exists())

        server.shutdown()
        server.server_close()  # otherwise the port still accepts, and the download waits
        done, installed = install(root, url)
        check("says so when it cannot download", done.returncode != 0 and b"Could not download" in done.stdout)
    print("installer:", "FAILED " + ", ".join(failed) if failed else "all passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
