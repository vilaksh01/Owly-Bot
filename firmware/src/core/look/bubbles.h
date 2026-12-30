// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The apps as a cloud of bubbles: where each one is while the cloud is dragged, thrown and zoomed. Bubbles are full
// size around the middle and shrink towards the edges, drawing closer together as they do, so none overlap.
#pragma once

namespace bubbles {

const int MOST = 48;    // bubbles
const float TILE = 54;  // across, at a zoom of 1
const float STEP = 62;  // from one to the next

struct Spot {
  float x, y;  // the middle
  float size;  // across
};

class Cloud {
 public:
  void begin(int count, float width, float height);  // the first one in the middle, at a zoom of 1
  void resize(int count);                            // apps came or went: the view stays

  int count() const { return count_; }
  Spot at(int i) const;            // on the screen, from its top left corner
  int middle() const;              // the one nearest to the middle, or -1
  int hit(float x, float y) const;  // the one under a finger, or -1

  void drag(float dx, float dy);              // the finger moved by this much
  void pinch(float by, float x, float y);     // two fingers moved apart by this factor, around a point
  void letGo(float vx, float vy);             // pixels per millisecond
  void hold();                                // a finger came down: it stops where it is
  void toggle();                              // everything in view, or back to full size
  void zoomFrom(float zoom) { zoom_ = zoom; }  // start here and grow or shrink to the zoom it was going to
  bool step(float ms);                        // time passes; false once it rests

  float zoom() const { return zoom_; }
  float fit() const;  // the zoom that shows them all
  float speed() const;

 private:
  int nearest(float& distance) const;
  int count_ = 0;
  float width_ = 320, height_ = 200;
  float x_ = 0, y_ = 0;  // the point of the cloud that is in the middle
  float vx_ = 0, vy_ = 0;
  float zoom_ = 1, wanted_ = 1;
  bool held_ = false;
};

}  // namespace bubbles
