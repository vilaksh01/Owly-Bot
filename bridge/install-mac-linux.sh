#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# Owly bridge setup for macOS and Linux. Run it once; it asks before changing anything of yours.
set -e
DIR="$HOME/.owly/bridge"
mkdir -p "$DIR"

# The bridge itself: from next to this file, from the Owly it came from, or else from the
# project's release, checked against the checksum published with it.
FROM="__OWLY__"
RELEASE="${OWLY_RELEASE_URL:-https://github.com/vilaksh01/Owly-Bot/releases/latest/download}"
HERE=$(cd "$(dirname "$0")" && pwd)

sha256_of() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }

if [ -f "$0" ] && [ -f "$HERE/owly.py" ]; then
  cp "$HERE/owly.py" "$DIR/owly.py"
else
  case "$FROM" in
    __*) # run from the project's website, not from an Owly
      curl -fsSL --connect-timeout 15 -o "$DIR/owly.py.new" "$RELEASE/owly.py" &&
        curl -fsSL --connect-timeout 15 -o "$DIR/owly.py.sha256" "$RELEASE/owly.py.sha256" || {
        echo "Could not download the bridge. Check your connection and run this again."; exit 1; }
      want=$(cut -d' ' -f1 "$DIR/owly.py.sha256")
      if [ "$(sha256_of "$DIR/owly.py.new")" != "$want" ]; then
        rm -f "$DIR/owly.py.new" "$DIR/owly.py.sha256"
        echo "The download does not match its checksum, so it was not installed."; exit 1
      fi
      mv "$DIR/owly.py.new" "$DIR/owly.py"; rm -f "$DIR/owly.py.sha256" ;;
    *) curl -fsS -o "$DIR/owly.py" "http://$FROM/bridge/owly.py" || {
        echo "Could not get the bridge. Turn on Wi-Fi on Owly, then run this again."; exit 1; } ;;
  esac
fi

command -v python3 >/dev/null || { echo "Install Python 3 first."; exit 1; }
echo "Installing..."
python3 -m venv "$DIR/venv" || { echo "On Ubuntu: sudo apt install python3-venv"; exit 1; }
RUN="$DIR/venv/bin/python"
"$RUN" -m pip install --quiet bleak pyserial

# Downloaded from your Owly, this knows which one is yours; otherwise it looks, and asks if
# there are several.
CODE="__CODE__"
case "$CODE" in
  __*) "$RUN" "$DIR/owly.py" device </dev/tty || true ;;
  *) "$RUN" "$DIR/owly.py" device "$CODE" || true ;;
esac

yes_to() { printf "%s [y/N] " "$1"; read -r answer </dev/tty; [ "$answer" = y ] || [ "$answer" = Y ]; }
if yes_to "Show Claude Code on Owly (adds hooks to your Claude settings, keeping a backup)?"; then
  "$RUN" "$DIR/owly.py" install claude
fi
if yes_to "Start the bridge automatically when you sign in?"; then
  "$RUN" "$DIR/owly.py" autostart
else
  echo "Starting it now. Press Ctrl+C to stop."
  exec "$RUN" "$DIR/owly.py" run
fi
