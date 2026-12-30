#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# Builds and runs the host tests with any C++ compiler, with the memory checks switched on.
set -e
cd "$(dirname "$0")/.."
OUT=$(mktemp -d)
c++ -std=c++11 -Wall -Wextra -g -fsanitize=address,undefined -Isrc test/host_tests.cpp src/core/calc.cpp src/core/script_text.cpp src/core/note_text.cpp src/core/owl_mind.cpp src/core/folders.cpp src/core/lang.cpp src/core/usage_bar.cpp src/core/beat.cpp src/core/png.cpp src/core/weather.cpp src/core/pointer.cpp src/core/controller.cpp src/core/cards.cpp src/core/music_log.cpp src/core/colour.cpp src/core/text_fit.cpp src/core/sent_rows.cpp src/core/small_blocks.cpp src/core/edge_light.cpp src/core/app_tone.cpp src/core/lamp_light.cpp src/core/bubbles.cpp src/core/update_seal.cpp src/core/command.cpp -o "$OUT/tests"
"$OUT/tests"
rm -rf "$OUT"
