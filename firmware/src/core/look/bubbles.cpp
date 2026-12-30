// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/bubbles.h"

#include <math.h>

#include <algorithm>

namespace bubbles {
namespace {

const float CLOSEST = 1.6f, FARTHEST = 0.45f;  // zoom
const float FULL = 0.5f, EDGE = 1.45f;         // of the way to the edge: full size up to here, smallest from here
const float SMALLEST = 0.22f;
const float FOCUS = 0.16f;       // how much larger the one in the middle is
const float INSIDE = STEP * 0.6f;  // no place between bubbles is farther from one than this

struct Cell {
  float x, y;
};

// Places on a honeycomb, from the middle outwards, in a cloud as wide as the screen is.
const Cell* cells() {
  static Cell list[MOST];
  static bool made = false;
  if (made) return list;
  const int REACH = 6, ALL = (2 * REACH + 1) * (2 * REACH + 1);
  Cell all[ALL];
  int n = 0;
  for (int row = -REACH; row <= REACH; row++)
    for (int col = -REACH; col <= REACH; col++)
      all[n++] = {(col + (row & 1) * 0.5f) * STEP, row * STEP * 0.866f};
  auto far = [](const Cell& c) { return c.x * c.x + 2.4f * c.y * c.y; };
  std::stable_sort(all, all + n, [&](const Cell& a, const Cell& b) { return far(a) < far(b) - 0.5f; });
  std::copy(all, all + MOST, list);
  made = true;
  return list;
}

float scaleAt(float d) {
  if (d <= FULL) return 1;
  if (d >= EDGE) return SMALLEST;
  return 1 - (d - FULL) / (EDGE - FULL) * (1 - SMALLEST);
}
// Where a bubble this far out is shown: the sum of the sizes on the way, which keeps the gaps in proportion.
float bend(float d) {
  if (d <= FULL) return d;
  float u = std::min(d, EDGE) - FULL, slope = (1 - SMALLEST) / (EDGE - FULL);
  return FULL + u - slope * u * u / 2 + std::max(0.0f, d - EDGE) * SMALLEST;
}

}  // namespace

void Cloud::begin(int count, float width, float height) {
  width_ = width, height_ = height;
  x_ = y_ = vx_ = vy_ = 0;
  zoom_ = wanted_ = 1;
  held_ = false;
  resize(count);
}

void Cloud::resize(int count) { count_ = std::max(0, std::min(count, MOST)); }

Spot Cloud::at(int i) const {
  float px = (cells()[i].x - x_) * zoom_, py = (cells()[i].y - y_) * zoom_;
  float d = hypotf(px / (width_ * 0.47f), py / (height_ * 0.42f));
  float k = d > 0 ? bend(d) / d : 1;
  float focus = std::max(0.0f, 1 - hypotf(px, py) / (STEP * zoom_ * 0.7f));
  return {width_ / 2 + px * k, height_ / 2 + py * k, TILE * zoom_ * scaleAt(d) * (1 + FOCUS * focus)};
}

int Cloud::nearest(float& distance) const {
  int best = -1;
  distance = 1e9f;
  for (int i = 0; i < count_; i++) {
    float d = hypotf(cells()[i].x - x_, cells()[i].y - y_);
    if (d < distance) distance = d, best = i;
  }
  return best;
}
int Cloud::middle() const {
  float distance;
  return nearest(distance);
}

int Cloud::hit(float x, float y) const {
  int best = -1;
  float closest = 1e9f;
  for (int i = 0; i < count_; i++) {
    Spot s = at(i);
    float d = hypotf(s.x - x, s.y - y);
    if (d < closest && d <= std::max(s.size * 0.55f, 16.0f)) closest = d, best = i;
  }
  return best;
}

void Cloud::hold() {
  held_ = true;
  vx_ = vy_ = 0;
}

void Cloud::drag(float dx, float dy) {
  float distance;
  nearest(distance);
  float give = distance > INSIDE ? 0.35f : 1;  // past the last one it pulls back
  x_ -= dx * give / zoom_, y_ -= dy * give / zoom_;
}

void Cloud::pinch(float by, float x, float y) {
  float to = std::max(FARTHEST, std::min(CLOSEST, zoom_ * by));
  float cx = x - width_ / 2, cy = y - height_ / 2;
  x_ += cx / zoom_ - cx / to, y_ += cy / zoom_ - cy / to;
  zoom_ = wanted_ = to;
}

void Cloud::letGo(float vx, float vy) {
  held_ = false;
  vx_ = vx, vy_ = vy;
}

float Cloud::speed() const { return hypotf(vx_, vy_); }

float Cloud::fit() const {
  float zoom = 1;
  for (int i = 0; i < count_; i++) {
    float d = hypotf(cells()[i].x / (width_ * 0.47f), cells()[i].y / (height_ * 0.42f));
    if (d > 0) zoom = std::min(zoom, 1.08f / d);
  }
  return std::max(FARTHEST, zoom);
}

void Cloud::toggle() {
  held_ = false;
  float all = fit();
  if (fabsf(wanted_ - 1) > 0.05f) wanted_ = 1;
  else if (all < 0.95f) wanted_ = all, vx_ = vy_ = 0;
  else wanted_ = 1.4f;  // they are all in view already
}

bool Cloud::step(float ms) {
  if (!count_) return false;
  ms = std::min(ms, 60.0f);
  bool moving = false;
  if (zoom_ != wanted_) {
    zoom_ += (wanted_ - zoom_) * (1 - expf(-ms / 70));
    if (fabsf(wanted_ - zoom_) < 0.004f) zoom_ = wanted_;
    moving = true;
  }
  if (held_) return moving;
  // Thrown, it glides and slows down.
  float slow = expf(-ms / 240);
  x_ -= vx_ * ms / zoom_, y_ -= vy_ * ms / zoom_;
  vx_ *= slow, vy_ *= slow;
  float distance;
  int i = nearest(distance);
  if (distance > INSIDE) vx_ *= 0.6f, vy_ *= 0.6f;  // past the last one
  if (speed() > 0.06f) return true;
  vx_ = vy_ = 0;
  // Then it comes to rest with a bubble in the middle; with all of them in view, in the middle of them all.
  bool everything = wanted_ < 0.95f && wanted_ <= fit() + 0.01f;
  float tx = everything ? 0 : cells()[i].x, ty = everything ? 0 : cells()[i].y;
  if (hypotf(tx - x_, ty - y_) < 0.3f) {
    x_ = tx, y_ = ty;
    return moving;
  }
  float near = 1 - expf(-ms / 90);
  x_ += (tx - x_) * near, y_ += (ty - y_) * near;
  return true;
}

}  // namespace bubbles
