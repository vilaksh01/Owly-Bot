// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Colour from how it looks, not from a hex code. A hue at a chosen lightness and chroma (OKLCH, which keeps
// equal lightness looking equally light across hues) becomes an sRGB colour, with its chroma lowered until it
// fits. Palettes made this way agree with one another and read the same whatever the hue.
#pragma once
#include <stdint.h>

uint32_t oklchToRgb(float lightness, float chroma, float hueDegrees);  // 0xRRGGBB
float hueOf(uint32_t rgb, float* chroma = nullptr);                    // 0..360, and how colourful it is
