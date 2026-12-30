#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#
# Builds the firmware's logic with this computer's C++ compiler and tests it, with the memory checks on.
# The logic is src/core, without the few files there that need Arduino's own types or its storage.
set -eu
cd "$(dirname "$0")/.."

set -- test/host_tests.cpp
for source in src/core/*.cpp src/core/*/*.cpp; do
  if ! grep -Eqs '<(Arduino|Preferences).h>' "$source" "${source%.cpp}.h"; then
    set -- "$@" "$source"
  fi
done

out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -g -fsanitize=address,undefined -Isrc "$@" -o "$out/tests"
"$out/tests"
