// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/colour.h"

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

static float decode(uint32_t v) {  // sRGB to linear light
  float c = (v & 255) / 255.0f;
  return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

float hueOf(uint32_t rgb, float* chroma) {
  float r = decode(rgb >> 16), g = decode(rgb >> 8), b = decode(rgb);
  float l = cbrtf(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b),
        m = cbrtf(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b),
        s = cbrtf(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
  float a = 1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s, bb = 0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s;
  if (chroma) *chroma = sqrtf(a * a + bb * bb);
  float h = atan2f(bb, a) * 180 / 3.14159265f;
  return h < 0 ? h + 360 : h;
}
