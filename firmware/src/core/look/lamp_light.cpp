// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/lamp_light.h"

#include <math.h>

namespace lamp {

float place(int side, int y) {
  float up = (y + 0.5f) / 5 * 0.25f;  // a side of the screen is a quarter of the ring
  return side ? 0.375f - up : 0.625f + up;
}

Lamp of(uint32_t rgb, float strength) {
  if (strength <= 0) return {};
  float r = powf((rgb >> 16 & 255) / 255.0f, 2.2f), g = powf((rgb >> 8 & 255) / 255.0f, 2.2f), b = powf((rgb & 255) / 255.0f, 2.2f);
  float top = fmaxf(r, fmaxf(g, b));
  if (top <= 0) return {};
  float k = powf(strength > 1 ? 1 : strength, 1.8f) / top;  // the colour at full, then how much of it
  return {r * k, g * k, b * k};
}

Lamp torch(uint32_t rgb, float strength) {
  const float MOST = 1.65f;  // of the 3 that white would be
  Lamp l = of(rgb, 1);
  float sum = l.r + l.g + l.b, k = (sum > MOST ? MOST / sum : 1) * powf(strength, 1.8f);
  return {l.r * k, l.g * k, l.b * k};
}

Feeling feelingOf(Mood mood) {
  const uint32_t PINK = 0xFF4F9A, BLUE = 0x4F7BFF, RED = 0xFF2A2A, ORANGE = 0xFF7A1A, GREEN = 0x22E07A;
  switch (mood) {
    case OWL_HAPPY: return {1.5f, 1.1f, 0};
    case OWL_PLAYFUL: return {2.2f, 1.1f, 0};
    case OWL_SURPRISED: return {2.0f, 1.2f, 0};
    case OWL_CURIOUS: return {1.4f, 1.0f, 0};
    case OWL_GROOVE: return {1.7f, 1.1f, 0};
    case OWL_DIZZY: return {3.5f, 1.0f, 0};
    case OWL_FOCUSED: return {0.8f, 0.8f, 0};
    case OWL_YAWN: return {0.7f, 0.6f, 0};
    case OWL_ASLEEP: return {0.5f, 0.45f, 0};
    case OWL_LOVE: return {1.4f, 1.1f, PINK};
    case OWL_SAD: return {0.6f, 0.6f, BLUE};
    case OWL_ANGRY: return {2.4f, 1.2f, RED};
    case OWL_GRUMPY: return {1.3f, 0.8f, ORANGE};
    case OWL_HOT: return {1.7f, 1.0f, ORANGE};
    case OWL_CHARGING: case OWL_FULL: return {1.0f, 1.0f, GREEN};
    case OWL_LOW: return {0.5f, 0.5f, RED};
    default: return {1.0f, 1.0f, 0};
  }
}

bool shows(bool calm, int glow, int saving, bool screenOn) {
  bool power = glow == 1 ? saving < 2 : !saving;
  return power && (!calm || (glow != 2 && screenOn));
}

Lamp towards(Lamp from, Lamp to, float ms, float riseMs, float fallMs) {
  float before = from.r + from.g + from.b, after = to.r + to.g + to.b;
  float k = 1 - expf(-ms / (after > before ? riseMs : fallMs));
  return {from.r + (to.r - from.r) * k, from.g + (to.g - from.g) * k, from.b + (to.b - from.b) * k};
}

uint8_t step(float value, unsigned frame) {
  static const uint8_t TURN[] = {0, 2, 1, 3};
  int quarters = (int)(value * 4 + 0.5f);
  if (quarters >= 255 * 4) return 255;
  if (quarters <= 0) return 0;
  return (uint8_t)(quarters / 4 + (quarters % 4 > TURN[frame % 4]));
}

}  // namespace lamp
