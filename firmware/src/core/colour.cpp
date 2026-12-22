// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/colour.h"

#include <math.h>

static float encode(float v) {  // linear light to sRGB
  v = v < 0 ? 0 : v > 1 ? 1 : v;
  return v <= 0.0031308f ? 12.92f * v : 1.055f * powf(v, 1.0f / 2.4f) - 0.055f;
}

uint32_t oklchToRgb(float L, float C, float h) {
  float r = 0, g = 0, b = 0;
  for (int i = 0; i < 48; i++) {
    float a = C * cosf(h * 3.14159265f / 180), bb = C * sinf(h * 3.14159265f / 180);
    float l_ = L + 0.3963377774f * a + 0.2158037573f * bb, m_ = L - 0.1055613458f * a - 0.0638541728f * bb,
          s_ = L - 0.0894841775f * a - 1.2914855480f * bb;
    float l = l_ * l_ * l_, m = m_ * m_ * m_, s = s_ * s_ * s_;
    r = 4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
    g = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
    b = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s;
    const float lo = -1e-4f, hi = 1.0001f;
    if (r >= lo && r <= hi && g >= lo && g <= hi && b >= lo && b <= hi) break;  // in range: done
    C *= 0.93f;  // too vivid for a screen: a little less colour, the same lightness
  }
  return (uint32_t)lroundf(encode(r) * 255) << 16 | (uint32_t)lroundf(encode(g) * 255) << 8 | (uint32_t)lroundf(encode(b) * 255);
}
