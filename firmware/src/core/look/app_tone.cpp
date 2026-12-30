// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/app_tone.h"

#include "core/look/colour.h"

AppTone appTone(AppTone::Kind kind, float hue) {
  static const struct {
    float disc, discC, ink, shade, shadeC, tint, tintC;
  } STEPS[] = {
      {0.62f, 0.20f, 1.0f, 0.46f, 0.15f, 0.87f, 0.08f},
      {0.85f, 0.17f, 0.24f, 0.70f, 0.15f, 0.96f, 0.05f},
      {0.42f, 0.02f, 1.0f, 0.26f, 0.01f, 0.80f, 0.02f},
      {0.60f, 0.02f, 1.0f, 0.42f, 0.02f, 0.86f, 0.01f},
  };
  const auto& s = STEPS[kind];
  return {oklchToRgb(s.disc, s.discC, hue), oklchToRgb(s.ink, s.ink < 1 ? 0.03f : 0, hue),
          oklchToRgb(s.shade, s.shadeC, hue), oklchToRgb(s.tint, s.tintC, hue)};
}

float appHue(const char* name) {
  uint32_t h = 2166136261u;  // FNV-1a
  for (; *name; name++) h = (h ^ (uint8_t)*name) * 16777619u;
  return (h >> 16) % 12 * 30.0f;  // twelve steps, far enough apart to tell
}
