// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/edge_light.h"

#include <stdlib.h>

#include <algorithm>
#include <initializer_list>

#include "test/check.h"

TEST(edgeLight) {
  using namespace edge;
  bool seen[AROUND] = {};
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      Spot s = spot(x, y);
      bool band = x < BAND || y < BAND || x >= W - BAND || y >= H - BAND;
      if (!band && s.strength) CHECK(!"light outside the band that is drawn");
      if (s.strength != spot(W - 1 - x, y).strength || s.strength != spot(x, H - 1 - y).strength) CHECK(!"lopsided");
      if (band) seen[s.around] = true;
    }
  CHECK(std::all_of(seen, seen + AROUND, [](bool v) { return v; }));
  CHECK(spot(160, 0).strength == FULL && spot(160, DEPTH).strength == 0 && spot(0, 0).strength == FULL);
  CHECK(spot(160, 0).around == 0 && spot(319, 120).around == 64 && spot(160, 239).around == 127);

  CHECK(mix(0x1234, 0xFFFF, 0) == 0x1234 && mix(0x1234, 0xABCD, FULL) == 0xABCD);

  Ring r, next;
  Sound quiet, loud, half, beat;
  loud.voice = 1, half.voice = 0.5f, beat.bass = 0.8f, beat.treble = 0.3f, beat.loud = 1;
  for (float& p : beat.pulse) p = 0.5f;
  const Hues hues = huesOf(0xF0342B);
  CHECK(!ring(Look::None, 0, hues, quiet, r));
  for (Look look : {Look::Yes, Look::No, Look::News}) {  // these end, and are dark by then, so nothing jumps
    float last = 0;
    for (float t = 0; ring(look, t, hues, quiet, r); t += 0.01f) {
      last = t;
      for (int i = 0; i < AROUND; i++)
        if (abs(r.strength[i] - r.strength[(i + 1) % AROUND]) > 5) CHECK(!"a hard edge");
    }
    CHECK(last > 0.5f && last < 2);
    ring(look, last, hues, quiet, r);
    CHECK(*std::max_element(r.strength, r.strength + AROUND) <= 3);
  }
  for (Look look : {Look::Work, Look::Ask, Look::Voice, Look::Music, Look::Calm}) {  // these go on, begin dark, and move smoothly
    CHECK(ring(look, 600, hues, loud, r));
    CHECK(ring(look, 0, hues, quiet, r) && *std::max_element(r.strength, r.strength + AROUND) == 0);
    for (float t = 1; t < 6; t += 1 / 30.0f) {
      ring(look, t, hues, half, r), ring(look, t + 1 / 30.0f, hues, half, next);
      for (int i = 0; i < AROUND; i++) {
        if (abs(r.strength[i] - next.strength[i]) > (look == Look::Music ? 9 : 4)) CHECK(!"it jumps in time");  // a beat is quick
        if (abs(r.strength[i] - r.strength[(i + 1) % AROUND]) > 3) CHECK(!"it has a seam");
      }
    }
  }
}

TEST(musicMovesTheLights) {
  using namespace edge;
  const Hues hues = huesOf(0xF0342B);
  Sound s;
  for (float& p : s.pulse) p = 0;
  float silent = lightAt(Look::Music, 1, 0.5f, hues, s).strength;
  s.loud = 1, s.bass = s.treble = 0.8f;
  float playing = lightAt(Look::Music, 1, 0.5f, hues, s).strength;
  for (float& p : s.pulse) p = 1;
  float beat = lightAt(Look::Music, 1, 0.5f, hues, s).strength;
  CHECK(silent > 0 && playing > silent && beat > playing && beat <= 1);
  for (float at = 0; at < 1; at += 0.01f) {
    Light l = lightAt(Look::Music, 1, at, hues, s);
    CHECK(l.strength >= 0 && l.strength <= 1);
  }
  CHECK(lightAt(Look::None, 1, 0.5f, hues, s).strength == 0);
}

TEST(eachLookDoesWhatItSays) {
  using namespace edge;
  const Hues hues = huesOf(0xF0342B);
  Sound quiet, speaking;
  speaking.voice = 1;
  auto at = [&](Look look, float t, float where, const Sound& s) { return lightAt(look, t, where, hues, s).strength; };
  CHECK(at(Look::Voice, 1, 0.5f, speaking) > at(Look::Voice, 1, 0.5f, quiet) + 0.3f);             // louder, brighter
  CHECK(at(Look::Voice, 1, 0.5f, speaking) > at(Look::Voice, 1, 0, speaking));                    // from the bottom
  CHECK(at(Look::Yes, 0.25f, 0.5f, quiet) > 0.5f && at(Look::Yes, 0.1f, 0, quiet) < 0.1f);        // rises
  CHECK(at(Look::No, 0.6f, 0.5f, quiet) > at(Look::No, 0.6f, 0, quiet));                          // drains downwards
  CHECK(at(Look::News, 0.5f, 0.25f, quiet) > 0.1f && at(Look::News, 0.5f, 0.75f, quiet) < 0.01f);  // goes round
  float low = 1, high = 0;
  for (float t = 1; t < 6; t += 0.05f) low = std::min(low, at(Look::Ask, t, 0.3f, quiet)), high = std::max(high, at(Look::Ask, t, 0.3f, quiet));
  CHECK(low < 0.45f && low > 0.35f && high > 0.95f);  // breathes, and never goes out
}
