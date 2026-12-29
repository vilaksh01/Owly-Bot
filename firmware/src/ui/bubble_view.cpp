// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/bubble_view.h"

#include <M5Unified.h>

#include "core/bubbles.h"
#include "core/settings.h"
#include "hal/fx.h"
#include "ui/fonts.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

namespace {

const int WIDE = 320, TOP = 28, BAND = 24, BANDS = 8, TALL = BAND * BANDS;
const int EDGE = 4, FACE = 80, SIDE = FACE + 2 * EDGE;  // a kept icon, with room for its badge
const uint32_t GROW_MS = 200;                           // an icon that has just been drawn grows into place

struct Kept {
  uint16_t* pixels;  // SIDE x SIDE, then the same at half the size
  uint32_t look, born;
  bool ready;
};
Kept kept[bubbles::MOST];
BubbleApps apps;
bubbles::Cloud cloud;
uint16_t* picture = nullptr;  // what the library shows when nothing moves
lv_image_dsc_t image;
lv_obj_t *view = nullptr, *caption = nullptr;
uint16_t ground;  // the background
int named = -1, pressed = -1;
bool moving = false, finger = false;
bool changed = false;  // since the last frame
uint32_t lastStep = 0;

struct Reach {
  int from, to;  // columns that hold anything
};
Reach before[BANDS];

// The finger
lv_point_t startAt, lastAt;
uint32_t startMs, lastMs;
bool still, pinching;  // still: it could yet be a tap
float vx, vy, apart;

float grown(const Kept& k, uint32_t now) {
  if (!k.ready) return 0;
  float p = min(1.0f, (now - k.born) / (float)GROW_MS);
  return 1 - (1 - p) * (1 - p) * (1 - p);
}

void keep(int i) {
  static lv_draw_buf_t* buffer = nullptr;
  Kept& k = kept[i];
  if (!buffer) buffer = lv_draw_buf_create(SIDE, SIDE, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
  if (!k.pixels) k.pixels = (uint16_t*)ps_malloc((SIDE * SIDE + SIDE * SIDE / 4) * 2);
  if (!buffer || !k.pixels) return;
  lv_obj_t* page = lv_obj_create(nullptr);
  lv_obj_t* o = box(page, 0, 0, SIDE, SIDE, pal->bg, 0);
  apps.draw(o, i, EDGE, FACE);
  if (lv_snapshot_take_to_draw_buf(o, LV_COLOR_FORMAT_RGB565, buffer) == LV_RESULT_OK) {
    for (int y = 0; y < SIDE; y++) memcpy(k.pixels + y * SIDE, buffer->data + y * buffer->header.stride, SIDE * 2);
    ground = k.pixels[0];  // as the library rounds it
    uint16_t* half = k.pixels + SIDE * SIDE;
    for (int y = 0; y < SIDE; y += 2)
      for (int x = 0; x < SIDE; x += 2) {
        const uint16_t* p = k.pixels + y * SIDE + x;
        uint32_t sum = 0;
        const uint16_t four[] = {p[0], p[1], p[SIDE], p[SIDE + 1]};
        for (uint16_t c : four) sum += (c | (uint32_t)c << 16) & 0x07E0F81F;
        sum = (sum >> 2) & 0x07E0F81F;
        *half++ = sum | sum >> 16;
      }
    if (!k.ready) k.born = millis();
    k.ready = true;
    k.look = apps.look(i);
  }
  lv_obj_delete(page);
}

inline uint32_t spread(uint16_t c) { return (c | (uint32_t)c << 16) & 0x07E0F81F; }
inline uint32_t mix(uint32_t a, uint32_t b, uint32_t of32) { return (a + (((b - a) * of32) >> 5)) & 0x07E0F81F; }

// Rows top .. top + BAND of a bubble, smoothed. Only what differs from the background is written.
void copyBubble(const Kept& k, const bubbles::Spot& s, int top, uint16_t* into) {
  bool small = s.size < FACE / 2;
  int side = small ? SIDE / 2 : SIDE;
  const uint16_t* pixels = small ? k.pixels + SIDE * SIDE : k.pixels;
  float across = s.size * SIDE / FACE, left = s.x - across / 2, up = s.y - across / 2;
  int32_t step = (int32_t)(side / across * 65536);
  int x0 = max(0, (int)ceilf(left)), x1 = min(WIDE - 1, (int)(left + across));
  int y0 = max(top, (int)ceilf(up)), y1 = min(top + BAND - 1, (int)(up + across));
  int32_t last = (side - 1) * 65536 - 1;
  for (int y = y0; y <= y1; y++) {
    int32_t v = (int32_t)((y - up) * step);
    if (v > last) break;
    const uint16_t* row = pixels + (v >> 16) * side;
    uint32_t down = (v >> 11) & 31;
    uint16_t* to = into + (y - top) * WIDE + x0;
    int32_t u = (int32_t)((x0 - left) * step);
    for (int x = x0; x <= x1 && u <= last; x++, u += step, to++) {
      const uint16_t* p = row + (u >> 16);
      uint16_t a = p[0], b = p[1], c = p[side], d = p[side + 1];
      if (a == b && c == d && a == c) {
        if (a != ground) *to = a;
        continue;
      }
      uint32_t right = (u >> 11) & 31;
      uint32_t out = mix(mix(spread(a), spread(b), right), mix(spread(c), spread(d), right), down);
      *to = out | out >> 16;
    }
  }
}

struct Frame {
  bubbles::Spot spots[bubbles::MOST];
  Reach reach[BANDS];
};
Frame frame;

void place(uint32_t now) {
  for (Reach& r : frame.reach) r = {WIDE, -1};
  for (int i = 0; i < cloud.count(); i++) {
    bubbles::Spot& s = frame.spots[i];
    s = cloud.at(i);
    s.size *= grown(kept[i], now) * (i == pressed ? 0.9f : 1);
    float half = s.size * SIDE / FACE / 2 + 1;
    if (s.size < 3 || s.x + half < 0 || s.x - half > WIDE || s.y + half < 0 || s.y - half > TALL) {
      s.size = 0;
      continue;
    }
    for (int b = max(0, (int)(s.y - half) / BAND); b < BANDS && b * BAND <= s.y + half; b++) {
      Reach& r = frame.reach[b];
      r.from = min(r.from, max(0, (int)(s.x - half)));
      r.to = max(r.to, min(WIDE - 1, (int)(s.x + half) + 1));
    }
  }
}

void drawBand(int b, uint16_t* into) {
  uint32_t two = ground | (uint32_t)ground << 16;
  uint32_t* p = (uint32_t*)into;
  for (int i = 0; i < WIDE * BAND / 2; i++) p[i] = two;
  for (int i = 0; i < cloud.count(); i++) {
    const bubbles::Spot& s = frame.spots[i];
    if (s.size) copyBubble(kept[i], s, b * BAND, into);
  }
}

void toPicture() {
  place(millis());
  for (int b = 0; b < BANDS; b++) drawBand(b, picture + b * BAND * WIDE);
}

void toPanel(uint16_t* one, uint16_t* two) {
  place(millis());
  M5.Display.waitDMA();
  M5.Display.startWrite();
  uint16_t* into = one;
  for (int b = 0; b < BANDS; b++) {
    Reach now = frame.reach[b], was = before[b];
    before[b] = now;
    int from = min(now.from, was.from), to = max(now.to, was.to);
    if (to < from) continue;  // nothing here, nor was there
    drawBand(b, into);
    int w = to - from + 1;
    uint16_t* out = into;  // packed to the width that is sent, in the panel's byte order
    for (int y = 0; y < BAND; y++) {
      const uint16_t* in = into + y * WIDE + from;
      for (int x = 0; x < w; x++) *out++ = __builtin_bswap16(in[x]);
    }
    M5.Display.waitDMA();
    M5.Display.pushImageDMA(from, TOP + b * BAND, w, BAND, (const lgfx::swap565_t*)into);
    if (two) into = into == one ? two : one;
    else M5.Display.waitDMA();
  }
  M5.Display.waitDMA();
  M5.Display.endWrite();
  uiPanelDrawn();
}

void showName() {
  int now = cloud.middle();
  if (now == named || !caption) return;
  named = now;
  lv_label_set_text(caption, now < 0 ? "" : apps.name(now).c_str());
}

void wake() {
  if (!moving) lastStep = millis();
  moving = changed = true;
}

void onFinger(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  lv_point_t at = lastAt;
  if (lv_indev_active()) lv_indev_get_point(lv_indev_active(), &at);
  uint32_t now = millis();
  if (code == LV_EVENT_PRESSED) {
    still = cloud.speed() < 0.15f;  // a touch on a moving cloud stops it
    cloud.hold();
    startAt = lastAt = at;
    startMs = lastMs = now;
    vx = vy = 0;
    finger = true, pinching = false;
    pressed = still ? cloud.hit(at.x, at.y - TOP) : -1;
    wake();
  } else if (code == LV_EVENT_PRESSING && finger) {
    if (pinching) return;
    if (still && abs(at.x - startAt.x) + abs(at.y - startAt.y) < 9) return;
    if (still) still = false, pressed = -1, lastAt = startAt;
    if (now == lastMs) return;
    int dx = at.x - lastAt.x, dy = at.y - lastAt.y;
    if (!dx && !dy && now - lastMs < 40) return;  // the panel reports less often than it is asked
    float ms = now - lastMs;
    vx = 0.4f * vx + 0.6f * dx / ms, vy = 0.4f * vy + 0.6f * dy / ms;
    cloud.drag(dx, dy);
    changed = true;
    lastAt = at, lastMs = now;
  } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    if (!finger) return;
    finger = false, pressed = -1;
    bool resting = now - lastMs > 80 || pinching;
    cloud.letGo(resting ? 0 : constrain(vx, -2.5f, 2.5f), resting ? 0 : constrain(vy, -2.5f, 2.5f));
    wake();
    if (code == LV_EVENT_PRESS_LOST || !still || pinching || now - startMs > 600) return;
    int i = cloud.hit(at.x, at.y - TOP);
    fxTap();
    if (i >= 0) apps.open(i);
    else cloud.toggle();
  }
}

void readPinch() {
  if (!finger) return;
  if (M5.Touch.getCount() < 2) {
    if (pinching && M5.Touch.getCount() == 1) {  // one finger is left: it drags from where it is
      auto t = M5.Touch.getDetail(0);
      lastAt = {t.x, t.y};
      lastMs = millis();
      vx = vy = 0;
      pinching = false;
    }
    return;
  }
  auto a = M5.Touch.getDetail(0), b = M5.Touch.getDetail(1);
  float now = max(20.0f, hypotf(a.x - b.x, a.y - b.y));
  if (pinching) cloud.pinch(now / apart, (a.x + b.x) / 2.0f, (a.y + b.y) / 2.0f - TOP);
  apart = now;
  pinching = true;
  still = false;
  pressed = -1;
  changed = true;
}

void onGone(lv_event_t* e) {
  if (lv_event_get_target(e) != view) return;  // the next page is built before this one is deleted
  view = caption = nullptr;
  moving = finger = false;
}

}  // namespace

void bubblesBuild(lv_obj_t* screen, const BubbleApps& list, bool opened) {
  apps = list;
  if (!picture) picture = (uint16_t*)ps_malloc(WIDE * TALL * 2);
  if (!picture) return;
  if (opened) {
    cloud.begin(apps.count, WIDE, TALL);
    if (!saving()) cloud.zoomFrom(0.7f);
  }
  cloud.resize(apps.count);
  uint32_t began = millis();
  for (int i = 0; i < cloud.count(); i++) {  // from the middle out; those left over follow one to a frame
    if (kept[i].ready && kept[i].look != apps.look(i)) keep(i);
    else if (!kept[i].ready && millis() - began < 30) keep(i);
    if (kept[i].ready && millis() - began < 30) kept[i].born = began - GROW_MS;
  }
  pressed = -1, finger = false;
  toPicture();
  image = lv_image_dsc_t();
  image.header.magic = LV_IMAGE_HEADER_MAGIC;
  image.header.cf = LV_COLOR_FORMAT_RGB565;
  image.header.w = WIDE, image.header.h = TALL;
  image.header.stride = WIDE * 2;
  image.data_size = WIDE * TALL * 2;
  image.data = (const uint8_t*)picture;
  view = lv_image_create(screen);
  lv_image_set_src(view, &image);
  lv_obj_set_pos(view, 0, TOP);
  lv_obj_set_clickable(view, true);
  lv_obj_set_gesture_bubble(view, false);  // sideways moves the cloud, not the page
  lv_obj_add_event_cb(view, onFinger, LV_EVENT_ALL, nullptr);
  lv_obj_add_event_cb(view, onGone, LV_EVENT_DELETE, nullptr);
  lv_obj_t* strip = box(screen, 0, TOP + TALL, WIDE, 240 - TOP - TALL, pal->bg, 0);
  caption = label(strip, "", &owlyFont14, pal->text, 0, 0, 200);
  lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(caption, LV_ALIGN_CENTER, 0, -1);
  named = -1;
  showName();
  moving = false;
  wake();
}

bool bubblesMoving() { return view && moving; }

void bubblesPoll(uint16_t* one, uint16_t* two) {
  if (!view || !moving) return;
  static bool wasDirect = false;
  static uint32_t frames = 0, since = 0, spent = 0;
  uint32_t now = millis();
  if (!frames) since = now, spent = 0;
  readPinch();
  bool more = cloud.step(now - lastStep);
  lastStep = now;
  int missing = -1;
  for (int i = 0; i < cloud.count(); i++) {
    if (!kept[i].ready && missing < 0) missing = i;
    more |= !kept[i].ready || now - kept[i].born < GROW_MS;
  }
  if (missing >= 0) keep(missing);
  if (!more && !changed && finger) return;  // held still
  changed = false;
  bool direct = one != nullptr;
  if (direct) {
    if (!wasDirect)
      for (Reach& r : before) r = {0, WIDE - 1};
    uint32_t t = micros();
    toPanel(one, two);
    spent += micros() - t;
  } else {
    toPicture();
    lv_obj_invalidate(view);
  }
  wasDirect = direct;
  frames++;
  showName();
  if (more || finger) return;
  moving = wasDirect = false;
  Serial.printf("bubbles: %u frames in %u ms, %u us each\n", (unsigned)frames, (unsigned)(millis() - since),
                (unsigned)(spent / frames));
  toPicture();  // the same picture, for the library to show from now on
  frames = 0;
}

void bubblesOpenMiddle() {
  if (view && cloud.middle() >= 0) apps.open(cloud.middle());
}
