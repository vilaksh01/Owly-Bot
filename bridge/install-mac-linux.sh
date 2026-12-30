#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#
# Sets up the Owly bridge on macOS and Linux. Run it once. It asks before it changes anything of yours.
#
#   sh install-mac-linux.sh                       from a copy of the project
#   curl -fsSL http://owly-XXXX.local/bridge/unix | sh    from an Owly on your Wi-Fi
#
# Everything is a function and the last line starts it, so that a download that was cut short does nothing.
set -eu

# An Owly fills these in when it hands this file out: its address, and which one it is.
OWLY="__OWLY__"
CODE="__CODE__"

RELEASE="${OWLY_RELEASE_URL:-https://github.com/vilaksh01/Owly-Bot/releases/latest/download}"
DIR="$HOME/.owly/bridge"
PROGRAM="$DIR/owly.py"
PYTHON="$DIR/venv/bin/python"

fail() {
  echo "$1" >&2
  exit 1
}

filled_in() {
  case "$1" in __*) return 1 ;; esac
}

yes_to() {
  printf '%s [y/N] ' "$1"
  read -r answer </dev/tty || return 1
  [ "$answer" = y ] || [ "$answer" = Y ]
}

fetch() {
  curl -fsSL --connect-timeout 15 -o "$2" "$1"
}

sha256_of() {
  if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1
}

# Puts the bridge at $1: from this folder, from the Owly this file came from, or from the project's release.
get_program() {
  here=
  if [ -f "$0" ]; then here=$(cd "$(dirname "$0")" && pwd); fi
  if [ -n "$here" ] && [ -f "$here/pack.py" ]; then
    python3 "$here/pack.py" "$1"
  elif [ -n "$here" ] && [ -f "$here/owly.py" ]; then
    cp "$here/owly.py" "$1"
  elif filled_in "$OWLY"; then
    fetch "http://$OWLY/bridge/owly.py" "$1" ||
      fail "Could not get the bridge. Turn on Wi-Fi on Owly, then run this again."
  else
    { fetch "$RELEASE/owly.py" "$1" && fetch "$RELEASE/owly.py.sha256" "$1.sha256"; } ||
      fail "Could not download the bridge. Check your connection and run this again."
    [ "$(sha256_of "$1")" = "$(cut -d' ' -f1 "$1.sha256")" ] ||
      fail "The download does not match its checksum, so it was not installed."
  fi
}

install_program() {
  mkdir -p "$DIR"
  new=$(mktemp -d "$DIR/new.XXXXXX")
  trap 'rm -rf "$new"' EXIT
  get_program "$new/owly.py"
  mv "$new/owly.py" "$PROGRAM" # only now, so that a failed download leaves what you had
}

install_python_packages() {
  python3 -m venv "$DIR/venv" || fail "Python could not make a virtual environment. On Ubuntu: sudo apt install python3-venv"
  "$PYTHON" -m pip install --quiet bleak pyserial
}

choose_owly() {
  if filled_in "$CODE"; then
    "$PYTHON" "$PROGRAM" device "$CODE" || true
  else
    "$PYTHON" "$PROGRAM" device </dev/tty || true # looks for one, and asks if there are several
  fi
}

main() {
  command -v python3 >/dev/null || fail "Install Python 3 first."
  echo "Installing..."
  install_program
  install_python_packages
  choose_owly
  if yes_to "Show Claude Code on Owly (adds hooks to your Claude settings, keeping a backup)?"; then
    "$PYTHON" "$PROGRAM" install claude
  fi
  if yes_to "Start the bridge automatically when you sign in?"; then
    "$PYTHON" "$PROGRAM" autostart
  else
    echo "Starting it now. Press Ctrl+C to stop."
    rm -rf "$new" # exec leaves no shell to do it on the way out
    exec "$PYTHON" "$PROGRAM" run
  fi
}

main
