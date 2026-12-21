// SPDX-License-Identifier: Apache-2.0
#include "ui/owl_face.h"

#include <math.h>

#include "services/owl.h"

static const uint32_t EYE_WHITE = 0xF4F2EC, RIM = 0x17171C, PUPIL = 0x141418;

struct Eye {
  float open = 1;                 // 1 wide, 0 shut
  int shut = -1;                  // the line a shut eye draws: 1 a happy arch, -1 a sleeping curve
  int r = 60, iris = 30, pupil = 17;
  int cutIn = 0, cutOut = 0;      // how far a slanting lid comes down, by the beak and outside
  bool heart = false, spiral = false;
};

// The same colour, dimmer.
static uint32_t shade(uint32_t rgb, float k) {
  return (uint32_t)((rgb >> 16 & 255) * k) << 16 | (uint32_t)((rgb >> 8 & 255) * k) << 8 | (uint32_t)((rgb & 255) * k);
}

static uint32_t ink(M5Canvas& c, uint32_t rgb) { return c.color888(rgb >> 16, rgb >> 8 & 255, rgb & 255); }

// A blink that starts at `from` and takes 160 ms: 1 before and after, 0 half way.
static float blinkAt(uint32_t age, uint32_t from) {
  return age < from || age > from + 160 ? 1.0f : fabsf((age - from) / 80.0f - 1);
}

// A hooked beak seen from the front: round at the top, sides that draw in to a point, and the
// right half in shade. Drawn a row at a time so its edges stay smooth.
static void beakShape(M5Canvas& c, int cx, int top, int wide, int tall, uint32_t colour) {
  for (int row = 0; row < tall; row++) {
    float t = (row + 0.5f) / tall, half = wide / 2.0f;
    if (t < 0.22f) half *= sqrtf(1 - (0.22f - t) * (0.22f - t) / 0.0484f);
    else half *= 1 - powf((t - 0.22f) / 0.78f, 1.7f);
    int full = half;
    float edge = half - full;
    for (int side = -1; side <= 1; side += 2) {
      uint32_t tone = side < 0 ? colour : shade(colour, 0.72f);
      if (full) c.drawFastHLine(side < 0 ? cx - full : cx, top + row, full, ink(c, tone));
      c.drawPixel(side < 0 ? cx - full - 1 : cx + full, top + row, ink(c, shade(tone, edge)));
    }
  }
}

static void drawEye(M5Canvas& c, int side, int x, int y, const Eye& eye, float lookX, float lookY, uint32_t age) {
  if (eye.open < 0.25f) {  // shut: a curved lid, so it still reads as an eye
    if (eye.shut > 0) c.fillArc(x, y + 20, 42, 50, 220, 320, ink(c, EYE_WHITE));
    else c.fillArc(x, y - 20, 42, 50, 40, 140, ink(c, EYE_WHITE));
    return;
  }
  int r = eye.r;
  c.fillSmoothCircle(x, y, r, ink(c, RIM));
  c.fillSmoothCircle(x, y, r - 8, ink(c, EYE_WHITE));
  int ix = x + lookX * 16, iy = y + lookY * 14;
  if (eye.spiral) {  // rings that turn
    for (int k = 0; k < 3; k++) {
      int from = (age / 3 + k * 110) % 360;
      c.fillArc(x, y, 9 + k * 13, 15 + k * 13, from, from + 260, ink(c, SIGNAL));
    }
  } else if (eye.heart) {
    c.fillSmoothCircle(ix - 10, iy - 6, 12, ink(c, SIGNAL));
    c.fillSmoothCircle(ix + 10, iy - 6, 12, ink(c, SIGNAL));
    c.fillTriangle(ix - 21, iy - 1, ix + 21, iy - 1, ix, iy + 23, ink(c, SIGNAL));
  } else {
    c.fillSmoothCircle(ix, iy, eye.iris, ink(c, SIGNAL));
    c.fillSmoothCircle(ix, iy, eye.pupil, ink(c, PUPIL));
    c.fillSmoothCircle(ix + eye.pupil / 2, iy - eye.pupil / 2 - 2, 6, TFT_WHITE);
  }
  int lid = (1 - eye.open) * (r + 2);  // lids come from above and below
  if (lid > 0) {
    c.fillRect(x - r - 1, y - r - 1, 2 * r + 2, lid + 9, TFT_BLACK);
    c.fillRect(x - r - 1, y + r + 1 - lid - 8, 2 * r + 2, lid + 9, TFT_BLACK);
  }
  if (eye.cutIn || eye.cutOut) {  // a slanting lid with a heavy brow along it
    int in = x - side * (r + 2), out = x + side * (r + 2), top = y - r - 2;
    int yIn = top + eye.cutIn, yOut = top + eye.cutOut;
    c.fillTriangle(in, top - 12, out, top - 12, out, yOut, TFT_BLACK);
    c.fillTriangle(in, top - 12, out, yOut, in, yIn, TFT_BLACK);
    c.drawWideLine(in, yIn, out, yOut, 5, ink(c, EYE_WHITE));
  } else {  // the tuft at the outer corner
    c.fillTriangle(x + side * (r + 2), y - r - 6, x + side * (r / 3), y - r + 4, x + side * (r - 8), y - r + 26,
                   TFT_BLACK);
  }
}

void owlFaceDraw(OwlFace& f, M5Canvas& c, uint32_t now, float dt) {
  Mood mood = owlMood();
  uint32_t age = now - owlMoodAt();

  if ((int32_t)(now - f.aimAt) >= 0) {
    f.aimAt = now + random(900, 3200);
    f.aimX = random(-100, 101) / 100.0f;
    f.aimY = random(-60, 61) / 100.0f;
  }
  float tiltX, tiltY;
  owlTilt(tiltX, tiltY);
  f.lookX += (constrain(f.aimX * 0.7f + tiltX, -1.0f, 1.0f) - f.lookX) * min(1.0f, dt * 7);
  f.lookY += (constrain(f.aimY * 0.7f + tiltY * 0.5f, -1.0f, 1.0f) - f.lookY) * min(1.0f, dt * 7);
  if ((int32_t)(now - f.blinkAt) > 160) f.blinkAt = now + random(2000, 6000);
  float blink = (int32_t)(now - f.blinkAt) >= 0 ? blinkAt(now - f.blinkAt, 0) : 1;

  Eye left, right;
  left.open = right.open = blink;
  float lookX = f.lookX, lookY = f.lookY;
  int y = 76, shake = 0, gape = 0;  // gape: how far the beak is open
  switch (mood) {
    case OWL_WINK_LEFT:
    case OWL_WINK_RIGHT: {
      Eye& winking = mood == OWL_WINK_LEFT ? left : right;
      left.open = right.open = 1;
      winking.open = age < 120 ? 1 - age / 120.0f : age < 650 ? 0 : min(1.0f, (age - 650) / 120.0f);
      winking.shut = 1;
      lookX = lookY = 0;  // a wink is meant for you
      break;
    }
    case OWL_HAPPY:
      left.open = right.open = 0, left.shut = right.shut = 1;
      y += sinf(age / 130.0f) * 4;
      break;
    case OWL_BLINK_TWICE: left.open = right.open = min(blinkAt(age, 80), blinkAt(age, 340)); break;
    case OWL_SURPRISED:
      left.open = right.open = 1;
      left.r = right.r = 64, left.iris = right.iris = 36, left.pupil = right.pupil = 24;
      lookX = lookY = 0, gape = 6;
      break;
    case OWL_ASLEEP:
      left.open = right.open = age < 1400 ? 1 - age / 1400.0f : 0;
      y += sinf(age / 600.0f) * 3;  // breathing
      break;
    case OWL_ANGRY:
      left.open = right.open = 1;
      left.cutIn = right.cutIn = 66, left.cutOut = right.cutOut = 16;
      left.iris = right.iris = 25, left.pupil = right.pupil = 13;
      lookX = 0, lookY = 0.7f;
      shake = age < 1200 ? (age / 45 % 2 ? 3 : -3) : 0;
      break;
    case OWL_SAD:
      left.cutIn = right.cutIn = 14, left.cutOut = right.cutOut = 58;
      left.pupil = right.pupil = 22, lookY = 0.8f, lookX *= 0.3f;
      y += 4;
      break;
    case OWL_FOCUSED:
      left.cutIn = right.cutIn = 40, left.cutOut = right.cutOut = 34;
      lookX = fabsf(fmodf(age / 900.0f, 4) - 2) - 1, lookY = 0.7f;  // reading along
      break;
    case OWL_SIDE_EYE:
      left.cutIn = right.cutIn = left.cutOut = right.cutOut = 52;
      lookX = age < 1200 ? 1.2f : -1.2f, lookY = 0.1f;
      break;
    case OWL_DIZZY:
      left.spiral = right.spiral = true, left.open = right.open = 1;
      shake = sinf(age / 110.0f) * 7;
      break;
    case OWL_LOVE:
      left.heart = right.heart = true, lookX = lookY = 0;
      y += sinf(age / 140.0f) * 3;
      break;
    case OWL_YAWN: {
      float wide = sinf(PI * min(1.0f, age / (float)owlMoodMs(OWL_YAWN)));
      left.open = right.open = 1 - 0.85f * wide, gape = 12 * wide;
      break;
    }
    case OWL_CURIOUS:
      left.r = 66, left.iris = 33, right.r = 50, right.iris = 25, right.pupil = 14;
      break;
    case OWL_LOOKING: lookX = sinf(age / 420.0f) * 1.2f, lookY = 0; break;
    case OWL_PLAYFUL:  // bouncing, one wink and then the other
      y += -fabsf(sinf(age / 140.0f)) * 10 + 5;
      lookX = sinf(age / 190.0f), gape = 5;
      if (age > 900 && age < 1500) left.open = 0, left.shut = 1;
      if (age > 2000 && age < 2600) right.open = 0, right.shut = 1;
      break;
    case OWL_GRUMPY:  // one eye, grudgingly
      left.open = min(left.open, 1.0f), left.cutIn = 62, left.cutOut = 40;
      right.open = age < 1800 ? 0 : 1, right.cutIn = 62, right.cutOut = 40;
      lookX = -0.9f, lookY = 0.3f;
      break;
    case OWL_HOT:
      left.cutIn = right.cutIn = 42, left.cutOut = right.cutOut = 50;
      gape = 7 + sinf(age / 90.0f) * 4;  // panting
      break;
    default: break;
  }

  c.fillScreen(TFT_BLACK);
  drawEye(c, -1, 92 + shake, y, left, lookX, lookY, age);
  drawEye(c, 1, 228 + shake, y, right, lookX, lookY, age);
  uint32_t beak = SIGNAL;
  if (gape > 0) {
    beakShape(c, 160 + shake, y + 16, 30, 38, beak);
    beakShape(c, 160 + shake, y + 52 + gape, 18, 12, shade(beak, 0.8f));
  } else {
    beakShape(c, 160 + shake, y + 16, 30, 48, beak);
  }
  if (mood == OWL_HOT) {  // a bead of sweat
    int fall = age / 14 % 46;
    c.fillSmoothCircle(302, 36 + fall, 7, ink(c, EYE_WHITE));
    c.fillTriangle(295, 34 + fall, 309, 34 + fall, 302, 18 + fall, ink(c, EYE_WHITE));
  }
  if (mood == OWL_ASLEEP && age > 1400)
    for (int i = 0; i < 3; i++) {  // Zs that drift up and away, one after another
      float rise = fmodf((age - 1400) / 2400.0f + i / 3.0f, 1.0f), size = 12 + rise * 12;
      int zx = 190 + rise * 90, zy = 46 - rise * 42;
      uint32_t grey = ink(c, 0x8A8A94);
      c.drawWideLine(zx, zy, zx + size, zy, 2, grey);
      c.drawWideLine(zx + size, zy, zx, zy + size, 2, grey);
      c.drawWideLine(zx, zy + size, zx + size, zy + size, 2, grey);
    }
}

OwlPose owlPose() {
  uint32_t now = millis(), age = now - owlMoodAt();
  float tiltX, tiltY;
  owlTilt(tiltX, tiltY);
  OwlPose p = idlePose();
  p.lookX = constrain(p.lookX * 0.4f + tiltX, -1.0f, 1.0f);
  p.lookY = tiltY;
  switch (owlMood()) {
    case OWL_WINK_LEFT: p.wink = -1; break;
    case OWL_WINK_RIGHT: p.wink = 1; break;
    case OWL_HAPPY: p.happy = true, p.bob = -fabsf(sinf(age / 140.0f)) * 3; break;
    case OWL_BLINK_TWICE: p.open = min(blinkAt(age, 80), blinkAt(age, 340)) < 0.5f ? 0.12f : 1; break;
    case OWL_SURPRISED: p.open = 1, p.bob = -3; break;
    case OWL_ASLEEP: p.open = 0.12f, p.bob = sinf(now / 900.0f) * 3; break;
    case OWL_ANGRY: p.brow = 1, p.lookX = 0, p.lean = age < 1200 ? (age / 45 % 2 ? 2 : -2) : 0; break;
    case OWL_SAD: p.brow = -1, p.lookY = 1; break;
    case OWL_FOCUSED: p.open = 0.55f, p.lookY = 1, p.lookX = sinf(age / 600.0f); break;
    case OWL_SIDE_EYE: p.open = 0.55f, p.lookX = age < 1200 ? 1 : -1; break;
    case OWL_DIZZY: p.dizzy = true, p.lean = sinf(age / 110.0f) * 4; break;
    case OWL_LOVE: p.love = true; break;
    case OWL_YAWN: p.open = 0.3f; break;
    case OWL_CURIOUS: p.lean = sinf(age / 200.0f) * 3; break;
    case OWL_LOOKING: p.lookX = sinf(age / 420.0f); break;
    case OWL_PLAYFUL:
      p.happy = true, p.bob = -fabsf(sinf(age / 140.0f)) * 7, p.flap = fabsf(sinf(age / 90.0f)) * 7;
      break;
    case OWL_GRUMPY: p.brow = 1, p.open = 0.55f, p.lookX = -1; break;
    case OWL_HOT: p.sweat = true, p.open = 0.6f; break;
    default: break;
  }
  return p;
}
