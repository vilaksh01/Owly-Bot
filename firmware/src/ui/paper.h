// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The e-paper theme. Everything drawn is mapped to sixteen shades between ink and paper just before it reaches the panel, so
// pictures, icons and card apps follow without knowing about it.
#pragma once
#include <stdint.h>

// Pixels in the display's byte order; (x, y, width) place them on screen for the paper's grain.
// `negative` is for things drawn light on black, which become ink on paper.
void paperPixels(uint16_t* pixels, int x, int y, int w, int h, bool negative = false);
uint32_t paperColour(uint32_t rgb, bool negative = false);
