// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/owl_face.h"

#include <math.h>

#include "hal/beat.h"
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

// How the face is held.
struct Face {
  Eye left, right;
  float lookX, lookY;
  int y = 76, shake = 0, gape = 0;  // gape: how far the beak is open
};

static void lookAround(OwlFace& f, uint32_t now, float dt) {
  if ((int32_t)(now - f.aimAt) >= 0) {
    f.aimAt = now + random(900, 3200);
    f.aimX = random(-100, 101) / 100.0f;
    f.aimY = random(-60, 61) / 100.0f;
  }
  float tiltX, tiltY;
  owlTilt(tiltX, tiltY);
  f.lookX += (constrain(f.aimX * 0.7f + tiltX, -1.0f, 1.0f) - f.lookX) * min(1.0f, dt * 7);
  f.lookY += (constrain(f.aimY * 0.7f + tiltY * 0.5f, -1.0f, 1.0f) - f.lookY) * min(1.0f, dt * 7);
}

static void holdFace(Face& face, Mood mood, uint32_t age, float blink) {
  Eye &left = face.left, &right = face.right;
  float &lookX = face.lookX, &lookY = face.lookY;
  int &y = face.y, &shake = face.shake, &gape = face.gape;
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
    case OWL_GROOVE: {  // eyes shut in a smile, nodding to the music: on the beat when the microphone hears it
      left.open = right.open = 0, left.shut = right.shut = 1;
      float kick = beatPulse(millis());
      y += kick >= 0 ? sinf(age / 166.0f) * 2 - kick * 9 : sinf(age / 83.0f) * 5;
      shake = sinf(age / 166.0f) * 3;
      break;
    }
    case OWL_CHARGING:  // taking a drink: sleepy, content
      left.open = right.open = min(blink, 0.4f);
      y += sinf(age / 700.0f) * 2;
      gape = 3;
      break;
    case OWL_LOW:  // tired and a little cold
      left.cutIn = right.cutIn = 14, left.cutOut = right.cutOut = 58;
      left.pupil = right.pupil = 22, lookY = 0.8f, lookX *= 0.3f;
      left.open = right.open = min(blink, 0.75f);
      y += 5;
      shake = age < 1800 ? (age / 60 % 2 ? 1 : -1) : 0;
      break;
    case OWL_FULL:  // full up, and pleased about it
      left.open = right.open = 0, left.shut = right.shut = 1;
      y += -fabsf(sinf(age / 150.0f)) * 5;
      gape = age % 1400 < 300 ? 8 : 0;  // a small burp
      break;
    default: break;
  }
}

static void sweat(M5Canvas& c, uint32_t age) {
  int fall = age / 14 % 46;
  c.fillSmoothCircle(302, 36 + fall, 7, ink(c, EYE_WHITE));
  c.fillTriangle(295, 34 + fall, 309, 34 + fall, 302, 18 + fall, ink(c, EYE_WHITE));
}

static void headphones(M5Canvas& c, uint32_t age, int y, int shake) {  // and notes drifting off
  uint32_t cups = ink(c, shade(SIGNAL, 0.85f)), band = ink(c, shade(SIGNAL, 0.6f));
  for (int side = -1; side <= 1; side += 2) {
    int cx = 160 + side * 148 + shake;
    c.drawWideLine(cx - side * 2, y - 24, cx - side * 14, -6, 7, band);
    c.fillRoundRect(cx - 13, y - 26, 26, 64, 11, cups);
    c.fillRoundRect(cx - 7, y - 18, 14, 48, 7, ink(c, shade(SIGNAL, 0.45f)));
  }
  for (int i = 0; i < 2; i++) {
    float rise = fmodf(age / 2000.0f + i * 0.5f, 1.0f);
    int nx = 248 + sinf(rise * 7 + i) * 9 + i * 22, ny = 130 - rise * 112;
    uint32_t colour = ink(c, shade(SIGNAL, 1.0f - rise * 0.7f));
    c.fillSmoothCircle(nx, ny, 6, colour);
    c.drawWideLine(nx + 5, ny, nx + 5, ny - 22, 3, colour);
    c.drawWideLine(nx + 5, ny - 22, nx + 15, ny - 13, 3, colour);
  }
}

static void bolt(M5Canvas& c, uint32_t age) {  // it pulses while the owl drinks
  float k = 1 + 0.12f * sinf(age / 160.0f);
  int bx = 274, by = 14;
  uint32_t green = ink(c, GO_GREEN);
  c.fillTriangle(bx + 10 * k, by, bx - 12 * k, by + 34 * k, bx + 2 * k, by + 34 * k, green);
  c.fillTriangle(bx + 2 * k, by + 28 * k, bx + 18 * k, by + 28 * k, bx - 4 * k, by + 66 * k, green);
}

static void emptyBattery(M5Canvas& c, uint32_t age) {  // a sliver left, blinking
  uint32_t red = ink(c, SIGNAL);
  c.drawRoundRect(256, 10, 46, 24, 5, red);
  c.drawRoundRect(257, 11, 44, 22, 4, red);
  c.fillRect(302, 17, 4, 10, red);
  if (age / 450 % 2 == 0) c.fillRect(261, 15, 9, 14, red);
}

static void sparkles(M5Canvas& c, uint32_t age) {
  for (int i = 0; i < 5; i++) {  // sparkles that come and go
    int phase = (age / 140 + i * 3) % 12;
    if (phase > 6) continue;
    int size = 4 + (phase < 3 ? phase : 6 - phase) * 3;
    int sx = 30 + i * 62 + (i % 2) * 14, sy = i % 2 ? 150 : 24 + i * 5;
    uint32_t spark = ink(c, i % 2 ? GO_GREEN : EYE_WHITE);
    c.drawWideLine(sx - size, sy, sx + size, sy, 2, spark);
    c.drawWideLine(sx, sy - size, sx, sy + size, 2, spark);
  }
}

static void snores(M5Canvas& c, uint32_t age) {
  for (int i = 0; i < 3; i++) {  // Zs that drift up and away, one after another
    float rise = fmodf((age - 1400) / 2400.0f + i / 3.0f, 1.0f), size = 12 + rise * 12;
    int zx = 190 + rise * 90, zy = 46 - rise * 42;
    uint32_t grey = ink(c, 0x8A8A94);
    c.drawWideLine(zx, zy, zx + size, zy, 2, grey);
    c.drawWideLine(zx + size, zy, zx, zy + size, 2, grey);
    c.drawWideLine(zx, zy + size, zx + size, zy + size, 2, grey);
  }
}

void owlFaceDraw(OwlFace& f, M5Canvas& c, uint32_t now, float dt) {
  Mood mood = owlMood();
  uint32_t age = now - owlMoodAt();
  lookAround(f, now, dt);
  if ((int32_t)(now - f.blinkAt) > 160) f.blinkAt = now + random(2000, 6000);
  float blink = (int32_t)(now - f.blinkAt) >= 0 ? blinkAt(now - f.blinkAt, 0) : 1;

  Face face;
  face.left.open = face.right.open = blink;
  face.lookX = f.lookX, face.lookY = f.lookY;
  holdFace(face, mood, age, blink);
  const int y = face.y, shake = face.shake, gape = face.gape;

  c.fillScreen(TFT_BLACK);
  drawEye(c, -1, 92 + shake, y, face.left, face.lookX, face.lookY, age);
  drawEye(c, 1, 228 + shake, y, face.right, face.lookX, face.lookY, age);
  uint32_t beak = SIGNAL;
  if (gape > 0) {
    beakShape(c, 160 + shake, y + 16, 30, 38, beak);
    beakShape(c, 160 + shake, y + 52 + gape, 18, 12, shade(beak, 0.8f));
  } else {
    beakShape(c, 160 + shake, y + 16, 30, 48, beak);
  }
  if (mood == OWL_HOT) sweat(c, age);
  if (mood == OWL_GROOVE) headphones(c, age, y, shake);
  if (mood == OWL_CHARGING) bolt(c, age);
  if (mood == OWL_LOW) emptyBattery(c, age);
  if (mood == OWL_FULL && age < 3600) sparkles(c, age);
  if (mood == OWL_ASLEEP && age > 1400) snores(c, age);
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
    case OWL_GROOVE: {
      float kick = beatPulse(millis());
      p.happy = true, p.bob = kick >= 0 ? -kick * 6 : sinf(age / 83.0f) * 3, p.lean = sinf(age / 166.0f) * 3;
      break;
    }
    case OWL_CHARGING: p.open = 0.4f, p.bob = sinf(age / 700.0f) * 2; break;
    case OWL_LOW: p.brow = -1, p.open = 0.6f, p.lookY = 1, p.lean = age < 1800 ? (age / 60 % 2 ? 1 : -1) : 0; break;
    case OWL_FULL: p.happy = true, p.bob = -fabsf(sinf(age / 150.0f)) * 4; break;
    default: break;
  }
  return p;
}
