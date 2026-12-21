#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Builds and runs the host tests with any C++ compiler, with the memory checks switched on.
set -e
cd "$(dirname "$0")/.."
OUT=$(mktemp -d)
c++ -std=c++11 -Wall -Wextra -g -fsanitize=address,undefined -Isrc test/host_tests.cpp src/core/calc.cpp src/core/script_text.cpp src/core/note_text.cpp src/core/owl_mind.cpp -o "$OUT/tests"
"$OUT/tests"
rm -rf "$OUT"
