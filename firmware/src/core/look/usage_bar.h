// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Widths for a bar split into parts, such as the Storage screen's. No screen here, so it is tested on a computer.
#pragma once
#include <stdint.h>

// Fills `out` with the width in pixels of each part of `parts`, as a share of `total` over `width` pixels.
// A part that is not empty never shrinks out of sight (`least` pixels), and together they never pass `width`.
void barWidths(const uint64_t* parts, int count, uint64_t total, int width, int* out, int least = 3);
