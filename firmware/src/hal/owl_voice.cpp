// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/owl_voice.h"

#include <math.h>

namespace {
struct Hoot {
  uint16_t atMs, ms;
  float from, to;  // pitch at the start and the end
  float level, warble;
};
struct Call {
  Hoot hoots[4];
  uint8_t count;
  bool purr;      // the buzz flutters under the sound instead of following it
  uint16_t echo;  // ms until the sound comes back, softer, as if from a hollow tree; 0: none
};
const Call CALLS[(int)OwlCall::Count] = {
    /* hello   */ {{{0, 120, 600, 620, 0.6f, 0}, {210, 280, 690, 760, 0.8f, 0.006f}}, 2, false},
    /* playful */ {{{0, 90, 620, 700, 0.6f, 0}, {150, 90, 700, 800, 0.7f, 0}, {300, 240, 800, 920, 0.8f, 0.01f}}, 3, false},
    /* curious */ {{{0, 320, 560, 830, 0.7f, 0.004f}}, 1, false},
    /* angry   */ {{{0, 90, 500, 440, 0.9f, 0.02f}, {140, 90, 500, 440, 0.9f, 0.02f}, {280, 190, 520, 420, 1.0f, 0.03f}}, 3, false},
    /* grumpy  */ {{{0, 560, 520, 390, 0.6f, 0.012f}}, 1, false},
    /* dizzy   */ {{{0, 760, 700, 560, 0.6f, 0.09f}}, 1, true},
    /* love    */ {{{0, 200, 640, 660, 0.5f, 0.008f}, {280, 360, 660, 620, 0.55f, 0.008f}}, 2, true},
    /* notify: a two-note "hoo-hoo", the second lower, like a call across a field */
    {{{0, 260, 700, 740, 0.55f, 0.004f}, {380, 420, 640, 560, 0.6f, 0.006f}}, 2, false, 220},
    /* done: one warm hoot that lifts at the end, like a pleased "hoo!" */
    {{{0, 200, 640, 700, 0.5f, 0}, {260, 520, 720, 900, 0.6f, 0.005f}}, 2, false, 200},
    /* urgent: three firm calls, the last held, and not to be missed */
    {{{0, 200, 760, 680, 0.7f, 0.012f}, {300, 200, 760, 680, 0.7f, 0.012f}, {600, 420, 820, 640, 0.75f, 0.02f}},
     3, false, 160},
};
const int PEAK = 16000;  // half of the loudest the sample format can hold
int16_t* made[(int)OwlCall::Count];
size_t lengths[(int)OwlCall::Count];

uint32_t lasts(const Call& c) {
  uint32_t end = 0;
  for (int i = 0; i < c.count; i++) end = max<uint32_t>(end, c.hoots[i].atMs + c.hoots[i].ms);
  return end + (c.echo ? 3 * c.echo : 0);  // room for the echoes to fade
}
}  // namespace

const int16_t* owlVoice(OwlCall call, size_t& samples) {
  int i = (int)call;
  if (i < 0 || i >= (int)OwlCall::Count) return nullptr;
  if (!made[i]) {
    const Call& c = CALLS[i];
    lengths[i] = OWL_RATE * (lasts(c) + 20) / 1000;
    made[i] = (int16_t*)ps_calloc(lengths[i], sizeof(int16_t));
    if (!made[i]) return nullptr;
    uint32_t noise = 0x1234;
    for (int h = 0; h < c.count; h++) {
      const Hoot& hoot = c.hoots[h];
      size_t start = OWL_RATE * hoot.atMs / 1000, length = OWL_RATE * hoot.ms / 1000;
      float phase = 0, breath = 0;
      for (size_t n = 0; n < length && start + n < lengths[i]; n++) {
        float p = (float)n / length, t = (float)n / OWL_RATE;
        float hz = (hoot.from + (hoot.to - hoot.from) * p) * (1 + hoot.warble * sinf(2 * PI * 7 * t));
        phase += 2 * PI * hz / OWL_RATE;
        // swells in and dies away, like breath through a hollow
        float env = min(1.0f, p / 0.18f) * min(1.0f, (1 - p) / 0.45f);
        env *= env * (3 - 2 * env);
        noise = noise * 1103515245u + 12345u;
        breath += 0.12f * ((int)(noise >> 16 & 255) / 128.0f - 1 - breath);
        float wave = sinf(phase) + 0.2f * sinf(2 * phase) + 0.05f * sinf(3 * phase) + 0.16f * breath;
        made[i][start + n] = (int16_t)constrain(wave * env * hoot.level * 19000, -32000.0f, 32000.0f);
      }
    }
    // Each pass adds the sound as it was heard one echo ago, so it comes back more than once, fainter.
    for (size_t n = OWL_RATE * c.echo / 1000; c.echo && n < lengths[i]; n++)
      made[i][n] += (int16_t)(made[i][n - OWL_RATE * c.echo / 1000] * 0.3f);
    // The little speaker rattles when it is driven to its limit: keep the loudest moment well under.
    int peak = 1;
    for (size_t n = 0; n < lengths[i]; n++) peak = max(peak, abs((int)made[i][n]));
    if (peak > PEAK) {
      float k = (float)PEAK / peak;
      for (size_t n = 0; n < lengths[i]; n++) made[i][n] = (int16_t)(made[i][n] * k);
    }
  }
  samples = lengths[i];
  return made[i];
}

int owlBuzz(OwlCall call, uint16_t* pattern, int most) {
  int i = (int)call, n = 0;
  if (i < 0 || i >= (int)OwlCall::Count) return 0;
  const Call& c = CALLS[i];
  if (c.purr) {
    while (n + 1 < most && n < 6) pattern[n++] = 80, pattern[n++] = 60;
    return n;
  }
  for (int h = 0; h < c.count && n + 1 < most; h++) {
    uint16_t on = constrain(c.hoots[h].ms * 7 / 10, 70, 120);  // a tap on each beat, not a drone
    uint16_t until = h + 1 < c.count ? c.hoots[h + 1].atMs - c.hoots[h].atMs : on + 1;
    pattern[n++] = on;
    pattern[n++] = until > on ? until - on : 1;
  }
  return n;
}
