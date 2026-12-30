#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#
# Builds the firmware's logic with this computer's C++ compiler and tests it, with the memory checks on.
#   sh firmware/test/run.sh            all of it
#   sh firmware/test/run.sh gauge      only the tests with "gauge" in their file or name
# The logic is src/core, without the few files there that need Arduino's own types or its storage.
# Give CHECKS other compiler flags, and OUT a folder to keep the program in, as tools/coverage.py does.
set -eu
cd "$(dirname "$0")/.."

if [ -z "${OUT:-}" ]; then
  OUT=$(mktemp -d)
  trap 'rm -rf "$OUT"' EXIT
fi
flags="-std=c++11 -Wall -Wextra -Werror -g ${CHECKS:--fsanitize=address,undefined -fno-sanitize-recover=undefined}"

{
  find test -name '*.cpp'
  for source in src/core/*.cpp src/core/*/*.cpp; do
    grep -Eqs '<(Arduino|Preferences).h>' "$source" "${source%.cpp}.h" || echo "$source"
  done
} > "$OUT/sources"
# Four at a time. A source's object is named after its path, as two folders may hold the same name.
# shellcheck disable=SC2016  # the inner shell reads these
CXX="${CXX:-c++}" FLAGS="$flags" OUT="$OUT" xargs -P 4 -n 1 sh -c \
  '$CXX $FLAGS -I. -Isrc -c "$1" -o "$OUT/$(echo "$1" | tr / _).o"' _ < "$OUT/sources"
# shellcheck disable=SC2086  # the flags are several words
"${CXX:-c++}" $flags "$OUT"/*.o -o "$OUT/tests"
"$OUT/tests" "$@"
