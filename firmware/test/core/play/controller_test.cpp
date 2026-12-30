// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/play/controller.h"
#include "core/play/pointer.h"

#include <stdlib.h>

#include <initializer_list>

#include "test/check.h"

// Play mode: every object with every move, as a game pad and as keys.
TEST(controllerTests) {
  {  // as swipes, a flick drags its own way, and a bat swing drags up: it used to send nothing
    int x = 0, y = 0;
    CHECK(flickDrag(Flick::Hit, x, y) && x == 0 && y < 0);
    CHECK(flickDrag(Flick::Up, x, y) && x == 0 && y < 0);
    CHECK(flickDrag(Flick::Down, x, y) && x == 0 && y > 0);
    CHECK(flickDrag(Flick::Left, x, y) && x < 0 && y == 0);
    CHECK(flickDrag(Flick::Right, x, y) && x > 0 && y == 0);
    CHECK(!flickDrag(Flick::None, x, y) && !flickDrag(Flick::SpinLeft, x, y));
  }
  // Nobody picks how it is sent: a mouse is a mouse, drag games are swiped, the rest are a pad where one is heard.
  CHECK(playOutputFor(PlayObject::Mouse, false) == PlayOutput::Mouse);
  CHECK(playOutputFor(PlayObject::Mouse, true) == PlayOutput::Mouse);
  for (PlayObject o : {PlayObject::Cue, PlayObject::Runner}) CHECK(playOutputFor(o, false) == PlayOutput::Swipe);
  for (PlayObject o : {PlayObject::Wheel, PlayObject::Board, PlayObject::Paddle, PlayObject::Plane}) {
    CHECK(playOutputFor(o, false) == PlayOutput::Pad);
    CHECK(playOutputFor(o, true) == PlayOutput::Swipe);  // an iPhone ignores a game pad
  }
  {  // the touchpad: still is still, a slow finger is not lost, a quick one goes further per pixel
    // Steps for a swipe of `pixels` at `speed` pixels a second, looked at every `every` ms.
    auto swipe = [](int pixels, float speed, int every) {
      PadPointer p;
      int total = 0, seen = 0;
      for (uint32_t ms = every; seen < pixels; ms += every) {
        int at = (int)(speed * ms / 1000);
        if (at > pixels) at = pixels;
        int x, y;
        p.move(at - seen, 0, 1000 + ms, x, y);
        CHECK(y == 0);
        seen = at, total += x;
      }
      return total;
    };
    int slow = swipe(20, 40, 12), quick = swipe(200, 600, 12);
    CHECK(slow >= 38 && slow <= 60);  // about two steps for a pixel: small things can be hit
    CHECK(quick >= 1500);             // one swipe goes most of the way across a screen
    int often = swipe(200, 600, 5), seldom = swipe(200, 600, 25);
    CHECK(abs(often - quick) < quick / 5 && abs(seldom - quick) < quick / 5);  // how often we look does not matter
    PadPointer a, b;
    int x, y, bx, by;
    a.move(0, 0, 10, x, y);
    CHECK(x == 0 && y == 0);
    a.move(-6, 0, 1000, x, y), b.move(6, 0, 1000, bx, by);
    CHECK(x < 0 && x == -bx);
    a.move(4, 4, 2000, x, y);
    CHECK(x == y && x > 0);  // a slanted swipe stays straight
    CHECK(padTap(0, 0, 80) && padTap(6, -5, 200));
    CHECK(!padTap(20, 0, 100) && !padTap(0, 0, 600));  // a slide or a long rest is not a click
  }

  const Flick moves[] = {Flick::None, Flick::Up,       Flick::Down,      Flick::Left,
                         Flick::Right, Flick::SpinLeft, Flick::SpinRight, Flick::Hit};
  auto buttons = [](PlayState s, PlayObject o, Flick f) {
    uint8_t r[PAD_REPORT];
    padReport(s, o, f, r);
    return r[0] | r[1] << 8;
  };
  PlayState still;
  still.steer = 0.05f, still.tilt = -0.05f;  // a resting hand
  for (int o = 0; o < (int)PlayObject::COUNT; o++) {
    uint8_t pad[PAD_REPORT];
    padReport(still, (PlayObject)o, Flick::None, pad);
    for (int i = 0; i < PAD_REPORT; i++) CHECK(pad[i] == 0);  // at rest nothing is sent, so nothing creeps
    for (Flick f : moves) {  // everything at once stays in range
      PlayState all;
      all.steer = all.tilt = all.spin = 1, all.power = 1;
      all.a = all.b = all.touch = all.drawing = true;
      padReport(all, (PlayObject)o, f, pad);
      for (int i = 2; i < PAD_REPORT; i++) CHECK((int8_t)pad[i] >= -127);
    }
  }
  auto stick = [](PlayState s, PlayObject o, Flick f, int axis) {
    uint8_t r[PAD_REPORT];
    padReport(s, o, f, r);
    return (int)(int8_t)r[axis];
  };
  PlayState s;
  s.steer = 1;
  CHECK(stick(s, PlayObject::Wheel, Flick::None, 2) == 127 && stick(s, PlayObject::Runner, Flick::None, 2) == 0);
  s = PlayState();
  CHECK(stick(s, PlayObject::Runner, Flick::Up, 3) == -127 && stick(s, PlayObject::Runner, Flick::Left, 2) == -127);
  CHECK(buttons(s, PlayObject::Board, Flick::Up) == 1 && buttons(s, PlayObject::Board, Flick::SpinRight) == 128);
  CHECK(buttons(s, PlayObject::Paddle, Flick::Hit) == 1 && buttons(s, PlayObject::Plane, Flick::Left) == 16);
  s.drawing = true, s.power = 0.5f;
  CHECK(buttons(s, PlayObject::Cue, Flick::None) == 0 && stick(s, PlayObject::Cue, Flick::None, 4) == 63);
  s.drawing = false, s.spin = -0.8f;  // let go with a twist: the shot and its spin
  CHECK(buttons(s, PlayObject::Cue, Flick::Hit) == 1 && stick(s, PlayObject::Cue, Flick::Hit, 5) < -90);
}
