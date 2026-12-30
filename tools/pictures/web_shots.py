# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Takes the web page's pictures (docs/images/web-*.png) without a device.

It serves the page from firmware/src/services/web_page.h with made-up answers, and photographs it with Chrome.

    python3 -m tools.pictures.web_shots        (CHROME=/path/to/chrome to choose the browser)
"""

import json
import os
import shutil
import subprocess
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

ROOT = Path(__file__).resolve().parents[2]
PROGRAM = """-- A dot that follows the way you tilt Owly.
-- by: nightjar
while true do
  local x, y = owly.tilt()
  owly.cls(0x000000)
  owly.disc(160 - x * 120, 105 + y * 80, 16, 0x2BE35A)
  owly.text(160, 190, "Tilt me", 0xFFFFFF, 2, true)
  owly.flip()
end
"""
STATUS = {
    "battery": 86,
    "links": 2,
    "bridge": True,
    "card": True,
    "version": "1.1.0",
    "accent": "#8B5CF6",
    "look": "dark",
    "mood": 2,
    "name": "Owly Pebble",
    "place": "",
}
# The page signs itself in, as a person would with the PIN.
SIGN_IN = "<script>localStorage.owlyHideSetup='';$('pin').value='000000';$('open').click()</script>"


def page():
    text = (ROOT / "firmware/src/services/web_page.h").read_text(encoding="utf-8")
    return text.split('R"HTML(', 1)[1].split(')HTML"', 1)[0] + SIGN_IN


class Device(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, body, kind="application/json"):
        data = body.encode() if isinstance(body, str) else json.dumps(body).encode()
        self.send_response(200)
        self.send_header("Content-Type", kind + "; charset=utf-8")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        url = urlparse(self.path)
        app = "app" in parse_qs(url.query) and parse_qs(url.query)["app"] == ["1"]
        answers = {
            "/api/status": STATUS,
            "/api/scripts": ["tilt.lua", "rain.lua", "dice.lua"] if app else ["hello.lua"],
            "/api/cards": {
                "cards": [],
                "kinds": [],
                "hues": [],
                "decos": [],
                "layouts": [],
                "sizes": [],
                "designs": [],
                "templates": [],
            },
            "/api/log": {"log": "", "running": True},
        }
        if url.path == "/":
            self.reply(page(), "text/html")
        elif url.path == "/api/script":
            self.reply(PROGRAM, "text/plain")
        elif url.path == "/api/startup":
            self.reply("", "text/plain")
        else:
            self.reply(answers.get(url.path, {}))

    def do_POST(self):
        self.reply("ok", "text/plain")


def main():
    chrome = (
        os.environ.get("CHROME")
        or shutil.which("google-chrome")
        or shutil.which("chromium")
        or "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
    )
    server = ThreadingHTTPServer(("127.0.0.1", 0), Device)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    for name, tab, height in (("web-home", "Home", 860), ("web-code", "Scripts", 860)):
        out = ROOT / "docs/images" / f"{name}.png"
        with tempfile.TemporaryDirectory() as profile:
            subprocess.run(
                [
                    chrome,
                    "--headless",
                    "--disable-gpu",
                    "--hide-scrollbars",
                    f"--user-data-dir={profile}",
                    f"--window-size=1100,{height}",
                    "--virtual-time-budget=4000",
                    f"--screenshot={out}",
                    f"http://127.0.0.1:{server.server_port}/?tab={tab}",
                ],
                check=True,
                capture_output=True,
                timeout=60,
            )
        print("wrote", out.relative_to(ROOT), f"({out.stat().st_size // 1024} KB)")
    server.shutdown()


if __name__ == "__main__":
    main()
