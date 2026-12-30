// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Bars: the widths of one split into parts, such as the Storage screen's, and the pace of a plan's limits. No screen here, so it is tested on a computer.
#pragma once
#include <stdint.h>

// Fills `out` with the width in pixels of each part of `parts`, as a share of `total` over `width` pixels.
// A part that is not empty never shrinks out of sight (`least` pixels), and together they never pass `width`.
void barWidths(const uint64_t* parts, int count, uint64_t total, int width, int* out, int least = 3);

// How much of a window of `whole` seconds has passed when `left` are left of it, in percent. -1 when that cannot be known.
int windowPassed(int32_t left, int32_t whole);
// Whether a plan is used faster than its time goes by, by enough to be worth showing.
bool aheadOfTime(int used, int passed);
