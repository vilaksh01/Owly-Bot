// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/lamp_light.h"
#include "core/look/colour.h"

#include <math.h>

#include <algorithm>

#include "test/check.h"

// Something to show is never darker than nothing to show: with the saver on, music used to put the lights out and silence
// brought them back.
TEST(lightsInSaver) {
  for (int glow = 0; glow < 3; glow++)
    for (int saving = 0; saving < 3; saving++)
      for (bool screen : {false, true})
        CHECK(!lamp::shows(true, glow, saving, screen) || lamp::shows(false, glow, saving, screen));
  CHECK(lamp::shows(false, 1, 1, true) && lamp::shows(false, 1, 1, false));       // On holds against the gentle saver
  CHECK(!lamp::shows(false, 0, 1, true) && !lamp::shows(true, 0, 1, true));       // Auto does not
  for (int glow = 0; glow < 3; glow++) CHECK(!lamp::shows(false, glow, 2, true));  // and nothing does against the strong one
  CHECK(lamp::shows(false, 2, 0, true) && !lamp::shows(true, 2, 0, true));        // Off is only about the calm light
}

TEST(sideLights) {
  using namespace lamp;
  for (int y = 0; y < 5; y++) {  // the bars are the two sides of the ring, and mirror each other
    CHECK(fabsf(place(0, y) + place(1, y) - 1) < 1e-5f);
    CHECK(place(0, y) > 0.62f && place(0, y) < 0.88f && (!y || place(0, y) > place(0, y - 1)));
  }
  Lamp off = of(0xFF0000, 0), full = of(0xFFFFFF, 1), dim = of(0x800000, 1);
  CHECK(off.r == 0 && full.r > 0.999f && full.g > 0.999f && dim.r > 0.999f && dim.g == 0);  // the hue at full, not a dark red

  for (float v = 0; v <= 255; v += 0.25f) {  // four frames together are the quarter step that one cannot show
    int sum = 0;
    for (unsigned i = 0; i < 4; i++) sum += step(v, i);
    CHECK(fabsf(sum / 4.0f - v) < 0.13f);
  }
  Lamp l;
  for (int i = 0; i < 100; i++) {
    Lamp before = l;
    l = towards(l, full, 8, 60, 180);
    CHECK(l.r >= before.r && l.r - before.r < 0.14f);
  }
  CHECK(l.r > 0.99f);

  for (uint32_t c : {0xFFFFFFu, 0xFF0000u, 0xFFB46Bu, 0x00FFFFu}) {  // a torch stays within what the supply gives
    Lamp a = torch(c, 1), b = torch(c, 0.5f);
    CHECK(a.r + a.g + a.b <= 1.651f && a.r + a.g + a.b > 0.99f && b.r + b.g + b.b < a.r + a.g + a.b);
  }

  for (int m = 0; m < OWL_MOODS; m++) {  // every mood glows
    Feeling feel = feelingOf((Mood)m);
    CHECK(feel.pace > 0.3f && feel.pace < 4 && feel.light > 0.3f && feel.light <= 1.25f);
  }
  CHECK(feelingOf(OWL_ASLEEP).pace < feelingOf(OWL_AWAKE).pace && feelingOf(OWL_AWAKE).pace < feelingOf(OWL_PLAYFUL).pace);

  // A slow breath moves through many steps, even on Low, and never jumps.
  edge::Hues hues = edge::huesOf(0xF0342B);
  float least = 255, most = 0, last = -1;
  for (float t = 2; t < 13; t += 0.008f) {
    edge::Light a = edge::lightAt(edge::Look::Calm, t, place(0, 2), hues, {});
    Lamp shown = of(a.colour, a.strength);
    float v = 255 * 0.27f * std::max(shown.r, std::max(shown.g, shown.b));
    if (last >= 0) CHECK(fabsf(v - last) < 1);
    last = v, least = std::min(least, v), most = std::max(most, v);
  }
  CHECK(least > 3 && most > 5 * least);

  float chroma = 1;  // themes give their own colours, and a grey one no colour at all
  CHECK(fabsf(hueOf(oklchToRgb(0.6f, 0.15f, 200)) - 200) < 3);
  hueOf(0x808080, &chroma);
  CHECK(chroma < 0.01f);
  CHECK(edge::huesOf(0x1E8BFF).stop[1] != hues.stop[1]);
}

TEST(aLampMovesTowardsItsColour) {
  using namespace lamp;
  Lamp from(0.2f, 0.4f, 0.6f), to(0.8f, 0.6f, 0.4f);
  Lamp l = towards(from, to, 100, 100, 1000);  // brighter: the quick time
  CHECK(l.r > 0.55f && l.r < 0.8f && l.g > 0.5f && l.g < 0.6f && l.b < 0.5f && l.b > 0.4f);
  l = towards(to, Lamp(), 100, 1, 1000);  // darker: the slow one
  CHECK(l.r > 0.7f && l.g > 0.5f && l.b > 0.35f);
  l = towards(from, to, 100000, 100, 100);
  CHECK(fabsf(l.r - to.r) < 0.001f && fabsf(l.g - to.g) < 0.001f && fabsf(l.b - to.b) < 0.001f);
}
