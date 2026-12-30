// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/bubbles.h"

#include <math.h>

#include "test/check.h"

TEST(bubbleCloud) {
  using namespace bubbles;
  Cloud c;
  c.begin(30, 320, 192);
  CHECK(c.middle() == 0 && fabsf(c.at(0).x - 160) < 0.01f && fabsf(c.at(0).y - 96) < 0.01f);
  CHECK(c.hit(160, 96) == 0 && c.hit(2, 2) == -1);
  auto apart = [&] {  // none runs into another, wherever the cloud is
    for (int i = 0; i < c.count(); i++)
      for (int j = 0; j < i; j++) {
        Spot a = c.at(i), b = c.at(j);
        if (a.x < -20 || a.x > 340 || a.y < -20 || a.y > 212) continue;
        CHECK(hypotf(a.x - b.x, a.y - b.y) > (a.size + b.size) / 2 - 2.5f);  // a couple of pixels, among the smallest
      }
  };
  apart();
  for (int i = 0; i < 40; i++) c.drag(-9, 4), apart();
  CHECK(c.middle() > 0);

  c.letGo(-2.5f, 1);  // thrown far past the end, it comes back to rest with an app in the middle
  int steps = 0;
  while (c.step(16) && steps < 400) steps++;
  Spot m = c.at(c.middle());
  CHECK(steps > 5 && steps < 150 && fabsf(m.x - 160) < 0.5f && fabsf(m.y - 96) < 0.5f);
  CHECK(!c.step(16));

  c.toggle();  // all of them
  while (c.step(16)) {}
  CHECK(c.zoom() < 0.95f);
  for (int i = 0; i < c.count(); i++) {
    Spot s = c.at(i);
    CHECK(s.x > 0 && s.x < 320 && s.y > 0 && s.y < 192 && c.hit(s.x, s.y) == i);
  }
  apart();
  c.toggle();
  while (c.step(16)) {}
  CHECK(fabsf(c.zoom() - 1) < 0.001f);

  c.begin(30, 320, 192);
  c.hold();
  Spot was = c.at(0);
  c.pinch(1.3f, was.x, was.y);  // what is between the fingers stays there
  CHECK(fabsf(c.at(0).x - was.x) < 0.01f && c.at(0).size > was.size * 1.29f);
  for (int i = 0; i < 20; i++) c.pinch(1.5f, 100, 50);
  CHECK(c.zoom() < 1.7f);
  for (int i = 0; i < 40; i++) c.pinch(0.5f, 100, 50);
  CHECK(c.zoom() > 0.4f);

  c.begin(0, 320, 192);  // no apps
  CHECK(c.middle() == -1 && c.hit(160, 96) == -1 && !c.step(16));
  c.begin(500, 320, 192);
  CHECK(c.count() == MOST);
}

TEST(aFewAppsAreAlreadyAllInView) {
  bubbles::Cloud c;
  c.begin(3, 320, 192);
  c.toggle();
  while (c.step(16)) {}
  CHECK(c.zoom() > 1);  // so it goes closer
  c.toggle();
  while (c.step(16)) {}
  CHECK(fabsf(c.zoom() - 1) < 0.01f);
  c.begin(0, 320, 192);
  CHECK(!c.step(16));
}
