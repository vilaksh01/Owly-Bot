// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/edge_light.h"

#include <math.h>

namespace edge {

static const float TURN = 6.2831853f;

static float clamp(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float ease(float t) {
  t = clamp(t);
  return t * t * (3 - 2 * t);
}
// How far apart two places on the ring are, 0..0.5.
static float apart(float a, float b) {
  float d = fabsf(a - b);
  d -= floorf(d);
  return d > 0.5f ? 1 - d : d;
}
static uint32_t blend(uint32_t a, uint32_t b, float k) {
  uint32_t out = 0;
  for (int shift = 0; shift < 24; shift += 8) {
    int from = a >> shift & 255, to = b >> shift & 255;
    out |= (uint32_t)(from + (to - from) * k + 0.5f) << shift;
  }
  return out;
}

Spot spot(int x, int y) {
  // The angle, measured as if the screen were square, so light goes round at an even pace.
  float u = (x + 0.5f - W / 2) / (W / 2), v = (y + 0.5f - H / 2) / (H / 2);
  float turn = atan2f(u, -v) / TURN;
  if (turn < 0) turn += 1;

  float fromLeft = x < W / 2 ? x : W - 1 - x, fromTop = y < H / 2 ? y : H - 1 - y, in;
  if (fromLeft < CORNER && fromTop < CORNER) {
    in = CORNER - sqrtf((CORNER - fromLeft) * (CORNER - fromLeft) + (CORNER - fromTop) * (CORNER - fromTop));
  } else {
    in = fminf(fromLeft, fromTop);
  }
  float left = clamp(1 - fmaxf(0, in) / DEPTH);
  return {(uint8_t)(turn * AROUND), (uint8_t)(left * left * FULL + 0.5f)};
}

// The owl's own light: its accent, a cool and a warm neighbour, and a glint of white, flowing round.
static uint32_t flow(float at, uint32_t accent) {
  const uint32_t stops[] = {accent, 0x5B7CFF, 0xB46BFF, 0xFFFFFF, 0xFF8A5B};
  const int n = sizeof(stops) / sizeof(*stops);
  float p = (at - floorf(at)) * n;
  int i = (int)p % n;
  return blend(stops[i], stops[(i + 1) % n], ease(p - (int)p));
}

bool ring(Look look, float t, uint32_t accent, float voice, Ring& out) {
  const uint32_t GREEN = 0x22E07A, RED = 0xFF2A3C;
  static const float LASTS[] = {0, 0, 0, 1.3f, 1.0f, 1.6f, 0};  // seconds; 0 goes on until told otherwise
  float lasts = LASTS[(int)look], in = ease(t / 0.35f);
  if (look == Look::None || (lasts > 0 && t >= lasts)) return false;
  for (int i = 0; i < AROUND; i++) {
    float at = (i + 0.5f) / AROUND, up = 1 - 2 * apart(at, 0);  // up: 1 at the top of the screen, 0 at the bottom
    float s = 0;
    uint32_t c = accent;
    switch (look) {
      case Look::Work:  // two soft lobes chase each other round
        c = flow(at - t * 0.10f, accent);
        s = in * (0.55f + 0.45f * powf(0.5f + 0.5f * cosf((at - t * 0.22f) * 2 * TURN), 2));
        break;
      case Look::Ask:  // breathes, slowly: it needs you
        s = in * (0.45f + 0.55f * (0.5f - 0.5f * cosf(t / 2.4f * TURN)));
        break;
      case Look::Yes:  // rises up both sides, meets at the top with a glint, and lets go
        c = blend(GREEN, 0xFFFFFF, 0.7f * ease(1 - fabsf(t - 0.5f) / 0.16f) * ease((up - 0.6f) / 0.4f));
        s = ease((ease(t / 0.5f) * 1.25f - up) / 0.25f) * (1 - ease((t - 0.75f) / 0.55f));
        break;
      case Look::No:  // drains down both sides
        c = RED;
        s = ease(t / 0.1f) * ease((1.25f - ease(t / 1.0f) * 1.5f - up) / 0.25f + 0.5f);
        break;
      case Look::News: {  // one comet round the ring, in the colour of the app that called
        float behind = ease(t / 1.4f) * 1.2f - at;
        s = ease(behind / 0.06f) * clamp(1 - behind / 0.45f) * (1 - ease((t - 1.2f) / 0.4f));
        s *= ease(at / 0.08f) * ease((1 - at) / 0.08f);  // it comes and goes softly at the top
        c = blend(accent, 0xFFFFFF, 0.6f * clamp(1 - behind / 0.12f));
        break;
      }
      case Look::Voice:  // swells from the bottom with the voice
        c = flow(at + t * 0.15f, accent);
        s = in * (0.40f + clamp(voice) * (0.25f + 0.5f * (1 - up)));
        break;
      default: break;
    }
    out.colour[i] = c;
    out.strength[i] = (uint8_t)(clamp(s) * FULL + 0.5f);
  }
  return true;
}

}  // namespace edge
