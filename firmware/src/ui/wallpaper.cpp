// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/wallpaper.h"

#include <M5Unified.h>
#include <SD.h>

#include "core/settings.h"
#include "core/store.h"
#include "ui/ui_kit.h"
#include "ui/walls_data.h"

namespace {

const int PIXELS = WALL_WIDTH * WALL_HEIGHT;
const char* const DRAWN[] = {"Dot field", "Sunset", "Contours"};
const int DRAWN_COUNT = sizeof(DRAWN) / sizeof(*DRAWN);
const int MAX_OWN = 12;
const size_t MAX_FILE = 400 * 1024;
const int MAX_THUMBS = 1 + DRAWN_COUNT + PHOTO_COUNT + MAX_OWN;

String own[MAX_OWN];
int ownCount = 0;
bool scanned = false;

void scan() {
  if (scanned) return;
  scanned = true;
  ownCount = 0;
  if (!storeReady()) return;
  File folder = SD.open("/owly/wallpapers");
  if (!folder || !folder.isDirectory()) return;
  for (File f = folder.openNextFile(); f && ownCount < MAX_OWN; f = folder.openNextFile()) {
    String name = f.name(), lower = name;
    lower.toLowerCase();
    if (!f.isDirectory() && !name.startsWith(".") && (lower.endsWith(".jpg") || lower.endsWith(".jpeg")))
      own[ownCount++] = name;
  }
  for (int i = 1; i < ownCount; i++)  // by name, so a choice stays put
    for (int k = i; k > 0 && own[k] < own[k - 1]; k--) {
      String swap = own[k];
      own[k] = own[k - 1];
      own[k - 1] = swap;
    }
}

// Designs made of the theme's colour and greys, so they follow the theme.
void drawn(M5Canvas& c, int which) {
  uint32_t night = 0x0A0A0D;
  int r = SIGNAL >> 16 & 255, g = SIGNAL >> 8 & 255, b = SIGNAL & 255;
  auto accent = [&](float k) { return c.color888(10 + (r - 10) * k, 10 + (g - 10) * k, 13 + (b - 13) * k); };
  auto grey = [&](int v) { return c.color888(v, v, v + 4); };
  c.fillScreen(c.color888(night >> 16, night >> 8 & 255, night & 255));
  if (which == 0) {  // a grid of dots that lights up towards one corner
    for (int y = 8; y < WALL_HEIGHT; y += 12)
      for (int x = 8; x < WALL_WIDTH; x += 12) {
        float near = 1.0f - hypotf(x - 300, y - 30) / 300.0f;
        float ring = fabsf(hypotf(x - 300, y - 30) - 120);
        if (ring < 9) c.fillSmoothCircle(x, y, 3, accent(0.95f - ring / 20));
        else c.fillSmoothCircle(x, y, 2, grey(22 + (int)(max(0.0f, near) * 46)));
      }
  } else if (which == 1) {  // a low sun cut into slats, over a grid running to the horizon
    for (int y = 0; y < 150; y++) c.drawFastHLine(0, y, WALL_WIDTH, accent(y > 70 ? (y - 70) / 420.0f : 0));
    for (int y = -62; y < 62; y++) {
      int half = sqrtf(62.0f * 62.0f - y * y), slat = y > 0 ? 1 + y / 14 : 0;
      if (y > 0 && y % 11 < slat) continue;
      c.drawFastHLine(160 - half, 96 + y, half * 2, accent(1.0f - (y + 62) / 260.0f));
    }
    c.fillRect(0, 150, WALL_WIDTH, 90, grey(8));
    for (int i = -12; i <= 12; i++) c.drawLine(160 + i * 10, 150, 160 + i * 70, 240, grey(36));
    for (int k = 1; k < 8; k++) c.drawFastHLine(0, 150 + k * k * 1.8f, WALL_WIDTH, grey(36));
  } else {  // the lie of some land
    for (int line = 0; line < 13; line++) {
      float base = 14 + line * 19;
      int px = 0, py = 0;
      for (int x = 0; x <= WALL_WIDTH; x += 8) {
        float swell = sinf(x / 47.0f + line * 0.55f) * 11 + sinf(x / 23.0f - line * 0.9f) * 5;
        float hill = 34 * expf(-powf((x - 215) / 70.0f, 2)) * expf(-powf((line - 6) / 4.0f, 2));
        int y = base + swell - hill;
        if (x) c.drawWideLine(px, py, x, y, line == 6 ? 1.3f : 0.6f, line == 6 ? accent(1) : grey(44));
        px = x;
        py = y;
      }
    }
  }
}

bool picture(M5Canvas& c, const uint8_t* data, size_t length) {
  // Zoom 0: scaled to fit the screen, keeping its shape.
  return c.drawJpg(data, length, 0, 0, WALL_WIDTH, WALL_HEIGHT, 0, 0, 0.0f, 0.0f, lgfx::middle_center);
}

bool ownPicture(M5Canvas& c, const String& name) {
  File f = SD.open("/owly/wallpapers/" + name);
  if (!f) return false;
  size_t length = f.size();
  uint8_t* data = length && length <= MAX_FILE ? (uint8_t*)ps_malloc(length) : nullptr;
  bool ok = data && f.read(data, length) == length;
  f.close();
  ok = ok && picture(c, data, length);
  free(data);
  return ok;
}

void describe(lv_image_dsc_t& image, const uint16_t* pixels, int w, int h) {
  image = {};
  image.header.magic = LV_IMAGE_HEADER_MAGIC;
  image.header.cf = LV_COLOR_FORMAT_RGB565_SWAPPED;
  image.header.w = w;
  image.header.h = h;
  image.header.stride = w * 2;
  image.data_size = w * h * 2;
  image.data = (const uint8_t*)pixels;
  lv_image_cache_drop(&image);
}

// Blends every pixel towards the background: a little everywhere, more under the header
// and the lower half, where the writing is.
void tone(uint16_t* pixels, uint32_t towards) {
  int tr = towards >> 19 & 31, tg = towards >> 10 & 63, tb = towards >> 3 & 31;
  for (int y = 0; y < WALL_HEIGHT; y++) {
    int k = y < 30 ? 130 : y < 120 ? 56 : 56 + (y - 120) * 130 / 120;  // of 256
    if (paperTheme()) k = min(232, k + 90);  // ink needs a pale page under it
    for (int x = 0; x < WALL_WIDTH; x++) {
      uint16_t v = __builtin_bswap16(pixels[y * WALL_WIDTH + x]);
      int r = v >> 11, g = v >> 5 & 63, b = v & 31;
      r += ((tr - r) * k) >> 8;
      g += ((tg - g) * k) >> 8;
      b += ((tb - b) * k) >> 8;
      pixels[y * WALL_WIDTH + x] = __builtin_bswap16((uint16_t)(r << 11 | g << 5 | b));
    }
  }
}

}  // namespace

int wallCount() {
  scan();
  return 1 + DRAWN_COUNT + PHOTO_COUNT + ownCount;
}

int wallFirstPicture() { return 1 + DRAWN_COUNT; }

void wallRescan() { scanned = false; }

String wallName(int choice) {
  scan();
  if (choice <= 0 || choice >= wallCount()) return "Plain";
  if (choice <= DRAWN_COUNT) return DRAWN[choice - 1];
  choice -= 1 + DRAWN_COUNT;
  if (choice < PHOTO_COUNT) return PHOTOS[choice].name;
  String name = own[choice - PHOTO_COUNT];
  return name.substring(0, name.lastIndexOf('.'));
}

bool wallPaint(int choice, uint16_t* out) {
  scan();
  if (!out) return false;
  memset(out, 0, PIXELS * 2);
  if (choice <= 0 || choice >= wallCount()) return false;
  M5Canvas canvas;
  canvas.setBuffer(out, WALL_WIDTH, WALL_HEIGHT, 16);
  if (choice <= DRAWN_COUNT) {
    drawn(canvas, choice - 1);
    return true;
  }
  choice -= 1 + DRAWN_COUNT;
  if (choice < PHOTO_COUNT) return picture(canvas, PHOTOS[choice].data, PHOTOS[choice].length);
  return ownPicture(canvas, own[choice - PHOTO_COUNT]);
}

const lv_image_dsc_t* wallBackdrop() {
  static uint16_t* pixels = nullptr;
  static lv_image_dsc_t image;
  static uint32_t made = 0;
  static bool good = false;
  if (cfg.wall == 0 || cfg.wall >= wallCount()) return nullptr;
  // What the picture depends on: the choice, light or dark, and the theme's colour.
  uint32_t wanted = 0x80000000u | cfg.wall | (darkTheme() ? 0x100 : 0) | (uint32_t)(cfg.skin & 15) << 12;
  if (wanted != made) {
    if (!pixels) pixels = (uint16_t*)ps_malloc(PIXELS * 2);
    if (!pixels) return nullptr;
    good = wallPaint(cfg.wall, pixels);
    if (good) tone(pixels, pal->bg);
    describe(image, pixels, WALL_WIDTH, WALL_HEIGHT);
    made = wanted;
  }
  return good ? &image : nullptr;
}

const lv_image_dsc_t* wallThumb(int choice) {
  struct Thumb {
    uint16_t* pixels;
    lv_image_dsc_t image;
    uint32_t made;
  };
  static Thumb thumbs[MAX_THUMBS];
  if (choice <= 0 || choice >= wallCount() || choice >= MAX_THUMBS) return nullptr;
  Thumb& t = thumbs[choice];
  uint32_t wanted = 0x80000000u | (cfg.skin & 15) | (uint32_t)(choice > DRAWN_COUNT + PHOTO_COUNT ? ownCount : 0) << 8;
  if (t.made == wanted) return &t.image;
  uint16_t* full = (uint16_t*)ps_malloc(PIXELS * 2);
  if (!t.pixels) t.pixels = (uint16_t*)ps_malloc(THUMB_WIDTH * THUMB_HEIGHT * 2);
  bool ok = full && t.pixels && wallPaint(choice, full);
  if (ok) {
    for (int y = 0; y < THUMB_HEIGHT; y++)
      for (int x = 0; x < THUMB_WIDTH; x++) {
        int sx = x * WALL_WIDTH / THUMB_WIDTH, sy = y * WALL_HEIGHT / THUMB_HEIGHT, r = 0, g = 0, b = 0;
        for (int i = 0; i < 4; i++) {  // four samples, so fine lines do not vanish
          uint16_t v = __builtin_bswap16(full[(sy + i / 2) * WALL_WIDTH + sx + i % 2]);
          r += v >> 11;
          g += v >> 5 & 63;
          b += v & 31;
        }
        t.pixels[y * THUMB_WIDTH + x] = __builtin_bswap16((uint16_t)((r / 4) << 11 | (g / 4) << 5 | (b / 4)));
      }
    describe(t.image, t.pixels, THUMB_WIDTH, THUMB_HEIGHT);
    t.made = wanted;
  }
  free(full);
  return ok ? &t.image : nullptr;
}
