// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/edge_light.h"

#include <math.h>

#include "core/look/colour.h"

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

Hues huesOf(uint32_t accent) {
  float chroma, h = hueOf(accent, &chroma);
  float c = chroma < 0.04f ? 0 : 0.21f;  // a grey theme glows grey
  return {{accent, oklchToRgb(0.64f, c, h - 34), oklchToRgb(0.60f, c, h - 68), oklchToRgb(0.86f, c * 0.65f, h),
           oklchToRgb(0.74f, c, h + 36)}};
}

uint32_t flow(float at, const Hues& hues) {
  const int n = sizeof(hues.stop) / sizeof(*hues.stop);
  float p = (at - floorf(at)) * n;
  int i = (int)p % n;
  return blend(hues.stop[i], hues.stop[(i + 1) % n], ease(p - (int)p));
}

// A breath: in, and more slowly out. 0..1.
static float breath(float t, float seconds) {
  float p = t / seconds;
  p -= floorf(p);
  return p < 0.42f ? ease(p / 0.42f) : 1 - ease((p - 0.42f) / 0.58f);
}

static Light music(float t, float at, float in, const Hues& hues, const Sound& sound) {
  float up = 1 - 2 * apart(at, 0), high = clamp(up * 2 - 0.5f);  // from the foot of the side lights to their top
  float right = 0.5f + 0.5f * clamp(sinf(at * TURN) * 2 + 0.5f) - 0.5f * clamp(0.5f - sinf(at * TURN) * 2);
  uint32_t colour = flow(at * 0.6f - t * 0.06f, hues);
  if (sound.pulse[0] < 0) {  // short bright pulses climbing, with a dim glow between
    float wave = 0.5f + 0.5f * cosf((t * sound.beat - high * 0.55f - right * 0.25f) * TURN);
    return {colour, in * (0.10f + 0.72f * wave * wave * wave)};
  }
  // The left follows the bass and the right the treble. Each beat climbs both, whiter when the music is loud.
  int step = (int)(high * 3.999f);
  float pulse = sound.pulse[step] + (sound.pulse[step + 1] - sound.pulse[step]) * (high * 4 - step);
  float band = clamp((sound.bass + (sound.treble - sound.bass) * right) * 1.5f), bar = clamp(band * 5 - high * 4);
  float s = (0.08f + 0.40f * bar + 0.55f * clamp(pulse)) * (0.6f + 0.4f * sound.loud);
  return {blend(colour, 0xFFFFFF, 0.35f * clamp(pulse) * sound.loud), clamp(in * s)};  // a loud beat adds up to more
}

static const float LASTS[] = {0, 0, 0, 1.3f, 1.0f, 1.6f, 0, 0, 0};  // seconds; 0 goes on until told otherwise
bool lightOver(Look look, float t) { return look == Look::None || (LASTS[(int)look] > 0 && t >= LASTS[(int)look]); }

Light lightAt(Look look, float t, float at, const Hues& hues, const Sound& sound) {
  const uint32_t GREEN = 0x22E07A, RED = 0xFF2A3C, accent = hues.stop[0], glint = hues.stop[3];
  float in = ease(t / 0.35f), up = 1 - 2 * apart(at, 0);  // up: 1 at the top of the screen, 0 at the bottom
  float s = 0;
  uint32_t c = accent;
  switch (look) {
    case Look::Work:  // two soft lobes chase each other round
      c = flow(at - t * 0.10f, hues);
      s = 0.5f + 0.5f * cosf((at - t * 0.22f) * 2 * TURN);
      s = in * (0.55f + 0.45f * s * s);
      break;
    case Look::Ask: {  // breathes, paler at its height: it needs you
      float b = breath(t, 2.4f);
      c = blend(accent, glint, 0.35f * b * b);
      s = in * (0.40f + 0.60f * b);
      break;
    }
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
      c = flow(at + t * 0.15f, hues);
      s = in * (0.40f + clamp(sound.voice) * (0.25f + 0.5f * (1 - up)));
      break;
    case Look::Music: return music(t, at, in, hues, sound);
    case Look::Calm: {  // breathes from the middle outwards while its colours drift by
      float b = breath(t, 5.2f), out = fabsf(up - 0.5f) * 4;
      c = flow(at * 0.8f - t * 0.055f, hues);
      s = in * (0.20f + 0.72f * b * (1 - 0.6f * clamp(out) * (1 - b)));
      break;
    }
    default: break;
  }
  return {c, clamp(s)};
}

bool ring(Look look, float t, const Hues& hues, const Sound& sound, Ring& out) {
  if (lightOver(look, t)) return false;
  for (int i = 0; i < AROUND; i++) {
    Light l = lightAt(look, t, (i + 0.5f) / AROUND, hues, sound);
    out.colour[i] = l.colour;
    out.strength[i] = (uint8_t)(l.strength * FULL + 0.5f);
  }
  return true;
}

}  // namespace edge
