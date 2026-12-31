# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Starting the bridge when you sign in."""

import os
import subprocess
import sys
from pathlib import Path

from owly_bridge.system import OS_NAME, program


def autostart_path():
    if OS_NAME == "mac":
        return Path.home() / "Library/LaunchAgents/local.owly.bridge.plist"
    if OS_NAME == "linux":
        return Path.home() / ".config/systemd/user/owly.service"
    return Path(os.environ.get("APPDATA", "")) / "Microsoft/Windows/Start Menu/Programs/Startup/owly.vbs"


def run_autostart(args):
    script = str(program())
    python = sys.executable
    if OS_NAME == "mac":
        path = Path.home() / "Library/LaunchAgents/local.owly.bridge.plist"
        log = Path.home() / "Library/Logs/owly.log"
        text = f"""<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>local.owly.bridge</string>
  <key>ProgramArguments</key><array>
    <string>{python}</string><string>-u</string><string>{script}</string><string>run</string>
  </array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>{log}</string>
  <key>StandardErrorPath</key><string>{log}</string>
</dict></plist>
"""
        on = [["launchctl", "load", "-w", str(path)]]
        off = [["launchctl", "unload", "-w", str(path)]]
    elif OS_NAME == "linux":
        path = Path.home() / ".config/systemd/user/owly.service"
        text = f"""[Unit]
Description=Owly bridge

[Service]
ExecStart="{python}" -u "{script}" run
Restart=always
RestartSec=5

[Install]
WantedBy=default.target
"""
        on = [["systemctl", "--user", "daemon-reload"], ["systemctl", "--user", "enable", "--now", "owly.service"]]
        off = [["systemctl", "--user", "disable", "--now", "owly.service"]]
    else:
        path = Path(os.environ["APPDATA"]) / "Microsoft/Windows/Start Menu/Programs/Startup/owly.vbs"
        windowless = Path(python).with_name("pythonw.exe")
        runner = windowless if windowless.exists() else Path(python)
        text = f'CreateObject("WScript.Shell").Run """{runner}"" ""{script}"" run", 0, False\n'
        on, off = [["wscript.exe", str(path)]], []

    if args.remove:
        for command in off:
            subprocess.call(command)
        path.unlink(missing_ok=True)
        print("removed", path)
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    for command in off:  # one that is running already would go on with the old program
        subprocess.run(command, capture_output=True, check=False)
    for command in on:
        subprocess.call(command)
    print("will start at login:", path)
