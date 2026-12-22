// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/saver.h"

#include <M5Unified.h>
#include <time.h>

#include <new>

#include "core/settings.h"
#include "core/state.h"
#include "ui/owl_face.h"
#include "ui/ui_kit.h"
#include "ui/wallpaper.h"
#include "core/lang.h"

namespace {

enum Style : uint8_t { OFF, CLOCK, PHOTOS, RAIN, STARS, EYES, STYLE_COUNT };
const char* const NAMES[] = {"Off", "Dot clock", "Photos", "Dot rain", "Star flight", "Night owl"};

const int PIXELS = 320 * 240;
const int COLUMNS = 32, ROWS = 24, STAR_COUNT = 150;
const uint32_t FRAME_MS = 33, PHOTO_MS = 15000, FADE_MS = 700;

struct Drop {
  float head, speed;
  int shown, length;
};
struct Star {
  float x, y, z;
  int16_t sx, sy;
};

// Everything one screensaver needs, kept only while one runs.
struct Scene {
  Drop drops[COLUMNS];
  Star stars[STAR_COUNT];
  uint16_t *from, *to, *mix;  // photographs, for the cross-fade
  M5Canvas* eyes;
  OwlFace face;
  int photo;
  uint32_t changedAt, fadeAt;
  char minute[6];
  uint8_t clockBits[5][5];  // what the big clock shows, to redraw only what changed
  int second;
};

Scene* scene = nullptr;
Style running = OFF;
uint32_t lastFrame = 0, startedAt = 0;

// Savers are light on black; on the e-paper theme that turns into ink on paper.
uint16_t rgb(uint32_t c) {
  if (paperTheme()) c = paperColour(c, true);
  return M5.Display.color565(c >> 16, c >> 8 & 255, c & 255);
}

uint32_t shade(uint32_t colour, float k) {
  return (uint32_t)((colour >> 16 & 255) * k) << 16 | (uint32_t)((colour >> 8 & 255) * k) << 8 |
         (uint32_t)((colour & 255) * k);
}

// Always five places ("12:59", " 9:41"), so the big clock does not jump about.
const char* clockText(char* out, size_t size) {
  if (!st.clockSet) {
    strlcpy(out, "--:--", size);
    return "";
  }
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  snprintf(out, size, "%5s", timeDigits(t.tm_hour, t.tm_min).c_str());
  return amPm(t.tm_hour);
}

// Dot-matrix writing on any surface.
void dots(lgfx::LGFXBase& to, const char* text, int x, int y, float pitch, uint32_t colour) {
  uint16_t ink = &to == (lgfx::LGFXBase*)&M5.Display ? rgb(colour) : to.color565(colour >> 16, colour >> 8 & 255, colour & 255);
  for (int i = 0; text[i]; i++)
    for (int cx = 0; cx < 5; cx++) {
      uint8_t bits = dotColumn(text[i], cx);
      for (int cy = 0; cy < 7; cy++)
        if (bits >> cy & 1) to.fillSmoothCircle(x + (i * 6 + cx) * pitch + pitch / 2, y + cy * pitch + pitch / 2, pitch * 0.4f, ink);
    }
}
int dotsWide(const char* text, float pitch) { return (strlen(text) * 6 - 1) * pitch; }

// ---------------------------------------------------------------- dot clock
void clockFrame(Scene& s) {
  const int pitch = 10, left = 15, top = 62;
  char now[6];
  const char* half = clockText(now, sizeof(now));
  time_t seconds = time(nullptr);
  int second = seconds % 60;
  if (second == s.second && !strcmp(now, s.minute)) return;
  bool newMinute = strcmp(now, s.minute) != 0;
  strlcpy(s.minute, now, sizeof(s.minute));
  s.second = second;
  M5.Display.startWrite();
  for (int i = 0; i < 5; i++)
    for (int cx = 0; cx < 5; cx++) {
      uint8_t bits = dotColumn(now[i], cx);
      if (i == 2 && second % 2) bits = 0;  // the colon beats
      uint8_t changed = bits ^ s.clockBits[i][cx];
      s.clockBits[i][cx] = bits;
      for (int cy = 0; cy < 7; cy++)
        if (changed >> cy & 1)
          M5.Display.fillSmoothCircle(left + (i * 6 + cx) * pitch + pitch / 2, top + cy * pitch + pitch / 2, 4,
                                      rgb(bits >> cy & 1 ? (i < 2 ? PAPER : SIGNAL) : 0x101014));
    }
  for (int i = 0; i < 60; i++)  // the seconds, one dot each
    M5.Display.fillSmoothCircle(13 + i * 5, 156, 1, rgb(i <= second ? SIGNAL : 0x2A2A30));
  if (newMinute && st.clockSet) {
    struct tm t;
    localtime_r(&seconds, &t);
    char date[32];
    dateText(date, sizeof(date), DATE_LONG, t.tm_wday, t.tm_mday, t.tm_mon, cfg.lang < LANG_ZH ? (int)cfg.lang : (int)LANG_EN);  // this font has no Asian letters
    M5.Display.setFont(&fonts::DejaVu18);
    M5.Display.setTextDatum(lgfx::middle_center);
    M5.Display.setTextColor(rgb(0x8A8A94), rgb(0));
    M5.Display.setTextPadding(320);
    M5.Display.drawString((*half ? String(half) + "  -  " + date : String(date)).c_str(), 160, 192);
    M5.Display.setTextPadding(0);
  }
  M5.Display.endWrite();
}

// ---------------------------------------------------------------- dot rain
// Cells behind the time stay dark, so it can be read.
bool reserved(int column, int row) { return column >= 3 && column <= 28 && row >= 8 && row <= 15; }

void cell(int column, int row, float light) {
  if (row < 0 || row >= ROWS || reserved(column, row)) return;
  M5.Display.fillSmoothCircle(column * 10 + 5, row * 10 + 5, 3, rgb(shade(SIGNAL, light)));
}

void rainFrame(Scene& s, float dt) {
  M5.Display.startWrite();
  for (int c = 0; c < COLUMNS; c++) {
    Drop& d = s.drops[c];
    d.head += d.speed * dt;
    while (d.shown < (int)d.head) {
      d.shown++;
      cell(c, d.shown, 1.0f);
      cell(c, d.shown - 1, 0.55f);
      cell(c, d.shown - 3, 0.3f);
      cell(c, d.shown - 6, 0.14f);
      cell(c, d.shown - d.length, 0);
    }
    if (d.shown - d.length >= ROWS) {
      d.head = -(float)random(1, 18);
      d.shown = (int)d.head;
      d.speed = random(50, 160) / 10.0f;
      d.length = random(7, 15);
    }
  }
  char now[6];
  clockText(now, sizeof(now));
  if (strcmp(now, s.minute)) {
    strlcpy(s.minute, now, sizeof(s.minute));
    M5.Display.fillRect(30, 84, 260, 72, rgb(0));
    dots(M5.Display, now, 160 - dotsWide(now, 8) / 2, 92, 8, PAPER);
  }
  M5.Display.endWrite();
}

// ---------------------------------------------------------------- star flight
void starFrame(Scene& s, float dt) {
  M5.Display.startWrite();
  for (Star& star : s.stars) {
    if (star.sx >= 0) M5.Display.fillRect(star.sx, star.sy, 2, 2, rgb(0));
    star.z -= dt * 0.35f;
    int x = 160 + star.x / star.z * 90, y = 118 + star.y / star.z * 90;
    if (star.z <= 0.06f || x < 0 || x > 318 || y < 0 || y > 238) {
      star.x = random(-1000, 1000) / 700.0f;
      star.y = random(-1000, 1000) / 900.0f;
      star.z = 1;
      star.sx = -1;
      continue;
    }
    if (y > 196 && x > 90 && x < 230) {  // leave the time clear
      star.sx = -1;
      continue;
    }
    star.sx = x;
    star.sy = y;
    float near = 1 - star.z;
    uint32_t colour = near > 0.82f ? SIGNAL : shade(PAPER, 0.25f + near * 0.75f);
    M5.Display.fillRect(x, y, near > 0.55f ? 2 : 1, near > 0.55f ? 2 : 1, rgb(colour));
  }
  char now[6];
  clockText(now, sizeof(now));
  if (strcmp(now, s.minute)) {
    strlcpy(s.minute, now, sizeof(s.minute));
    M5.Display.fillRect(92, 200, 136, 34, rgb(0));
    dots(M5.Display, now, 160 - dotsWide(now, 4) / 2, 204, 4, PAPER);
  }
  M5.Display.endWrite();
}

// ---------------------------------------------------------------- night owl
void eyeFrame(Scene& s, uint32_t now, float dt) {
  M5Canvas& c = *s.eyes;
  owlFaceDraw(s.face, c, now, dt);
  if (paperTheme()) paperPixels((uint16_t*)c.getBuffer(), 0, 34, 320, 150, true);
  M5.Display.startWrite();
  c.pushSprite(&M5.Display, 0, 34);
  char time_[6];
  clockText(time_, sizeof(time_));
  if (strcmp(time_, s.minute)) {
    strlcpy(s.minute, time_, sizeof(s.minute));
    M5.Display.fillRect(92, 196, 136, 34, rgb(0));
    dots(M5.Display, time_, 160 - dotsWide(time_, 4) / 2, 200, 4, 0x8A8A94);
  }
  M5.Display.endWrite();
}

// ---------------------------------------------------------------- photographs
void paintPhoto(Scene& s, uint16_t* into) {
  if (!wallPaint(s.photo, into)) return;
  M5Canvas c;
  c.setBuffer(into, 320, 240, 16);
  char now[6];
  clockText(now, sizeof(now));
  strlcpy(s.minute, now, sizeof(s.minute));
  dots(c, now, 17, 195, 5, 0x000000);  // a shadow, so it reads on a pale picture
  dots(c, now, 15, 193, 5, PAPER);
  if (paperTheme()) paperPixels(into, 0, 0, 320, 240);
}

void push(const uint16_t* pixels) {
  M5.Display.startWrite();
  M5.Display.pushImageDMA(0, 0, 320, 240, (const lgfx::swap565_t*)pixels);
  M5.Display.waitDMA();
  M5.Display.endWrite();
}

// Halfway between two pictures: `k` of 32 is how much of the new one.
void blend(const uint16_t* a, const uint16_t* b, uint16_t* out, uint32_t k) {
  for (int i = 0; i < PIXELS; i++) {
    uint32_t x = __builtin_bswap16(a[i]), y = __builtin_bswap16(b[i]);
    // Spread the channels apart so that all three can be mixed with one multiplication.
    x = (x | x << 16) & 0x07E0F81F;
    y = (y | y << 16) & 0x07E0F81F;
    uint32_t m = ((x * (32 - k) + y * k) >> 5) & 0x07E0F81F;
    out[i] = __builtin_bswap16((uint16_t)(m | m >> 16));
  }
}

int nextPhoto(int after) {
  int next = after + 1;
  return next >= wallCount() ? wallFirstPicture() : next;
}

void photoFrame(Scene& s, uint32_t now) {
  if (s.fadeAt) {
    uint32_t done = now - s.fadeAt;
    if (done >= FADE_MS) {
      uint16_t* swap = s.from;
      s.from = s.to;
      s.to = swap;
      s.fadeAt = 0;
      s.changedAt = now;
      push(s.from);
      return;
    }
    blend(s.from, s.to, s.mix, done * 32 / FADE_MS);
    push(s.mix);
    return;
  }
  char time_[6];
  clockText(time_, sizeof(time_));
  if (strcmp(time_, s.minute)) {  // the minute turned
    paintPhoto(s, s.from);
    push(s.from);
  }
  if (now - s.changedAt >= PHOTO_MS) {
    s.photo = nextPhoto(s.photo);
    paintPhoto(s, s.to);
    s.fadeAt = millis() | 1;
  }
}

void release() {
  if (!scene) return;
  delete scene->eyes;
  free(scene->from);
  free(scene->to);
  free(scene->mix);
  delete scene;
  scene = nullptr;
}

}  // namespace

int saverCount() { return STYLE_COUNT; }
const char* saverName(int style) { return NAMES[style >= 0 && style < STYLE_COUNT ? style : OFF]; }
bool saverRunning() { return running != OFF; }

void saverStart(int style) {
  if (style <= OFF || style >= STYLE_COUNT) return;
  release();
  scene = new (std::nothrow) Scene();
  if (!scene) return;
  Scene& s = *scene;
  s.second = -1;
  if (style == PHOTOS) {
    s.from = (uint16_t*)ps_malloc(PIXELS * 2);
    s.to = (uint16_t*)ps_malloc(PIXELS * 2);
    s.mix = (uint16_t*)ps_malloc(PIXELS * 2);
    if (!s.from || !s.to || !s.mix) return release();
  } else if (style == EYES) {
    s.eyes = new (std::nothrow) M5Canvas(&M5.Display);
    if (!s.eyes) return release();
    s.eyes->setPsram(true);
    s.eyes->setColorDepth(16);
    if (!s.eyes->createSprite(320, 150)) return release();
  }
  for (Drop& d : s.drops) {
    d.head = -(float)random(0, 24);
    d.shown = (int)d.head;
    d.speed = random(50, 160) / 10.0f;
    d.length = random(7, 15);
  }
  for (Star& star : s.stars) star = {random(-1000, 1000) / 700.0f, random(-1000, 1000) / 900.0f, random(10, 100) / 100.0f, -1, 0};
  running = (Style)style;
  startedAt = millis();
  lastFrame = 0;
  M5.Display.waitDMA();
  M5.Display.fillScreen(rgb(0));
  if (running == PHOTOS) {  // start with your wallpaper, if it is a photograph
    s.photo = cfg.wall >= wallFirstPicture() && cfg.wall < wallCount() ? cfg.wall : wallFirstPicture();
    paintPhoto(s, s.from);
    push(s.from);
    s.changedAt = millis();
  }
}

void saverStop() {
  if (running == OFF) return;
  running = OFF;
  M5.Display.waitDMA();
  release();
}

void saverTick(uint32_t now) {
  if (running == OFF || !scene || now - lastFrame < FRAME_MS) return;
  float dt = lastFrame ? min(0.1f, (now - lastFrame) / 1000.0f) : 0.033f;
  lastFrame = now;
  Scene& s = *scene;
  switch (running) {
    case CLOCK: clockFrame(s); break;
    case PHOTOS: photoFrame(s, now); break;
    case RAIN: rainFrame(s, dt); break;
    case STARS: starFrame(s, dt); break;
    case EYES: eyeFrame(s, now, dt); break;
    default: break;
  }
}
