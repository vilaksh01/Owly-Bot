// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <M5Unified.h>

#include "core/sent_rows.h"
#include "hal/fx.h"
#include "ui/display.h"
#include "ui/edge_glow.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static uint16_t *bandOne = nullptr, *bandTwo = nullptr;  // what the library draws into
static uint16_t* aside = nullptr;    // drawn into this instead of the panel
static uint16_t* capture = nullptr;  // and copied into this one too, for a screenshot
static SentRows sentRows;
static bool sendingAll = false;  // send rows the panel already has too, to see what leaving them out is worth
static uint32_t rowsDrawn = 0, rowsSent = 0;
static uint32_t secondDrawn = 0, secondSent = 0;

static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  int w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  fxBuzzPoll();
  if (paperTheme()) paperPixels((uint16_t*)px, a->x1, a->y1, w, h);
  edgeGlowUnder((const uint16_t*)px, a->x1, a->y1, w, h);
  if (aside) {
    for (int row = 0; row < h; row++)
      memcpy(aside + (a->y1 + row) * 320 + a->x1, (const uint16_t*)px + row * w, w * 2);
    lv_display_flush_ready(d);
    return;
  }
  edgeGlowOver((uint16_t*)px, a->x1, a->y1, w, h);
  if (capture)
    for (int row = 0; row < h; row++) {
      uint16_t* to = capture + (a->y1 + row) * 320 + a->x1;
      const uint16_t* from = (const uint16_t*)px + row * w;
      for (int x = 0; x < w; x++) to[x] = __builtin_bswap16(from[x]);
    }
  // The other buffer may still be on its way, and is drawn into next. Sending would wait for it; skipping must too.
  M5.Display.waitDMA();
  if (sendingAll) sentRows.forget();
  rowsDrawn += h, secondDrawn += h;
  int first, count;
  for (int from = 0; sentRows.next((const uint16_t*)px, a->x1, a->y1, w, h, from, first, count); from = first + count) {
    if (M5.Display.getStartCount() == 0) M5.Display.startWrite();
    M5.Display.pushImageDMA(a->x1, a->y1 + first, w, count, (const lgfx::swap565_t*)px + first * w);
    rowsSent += count, secondSent += count;
  }
  if (lv_display_flush_is_last(d) && M5.Display.getStartCount()) {  // give the bus back: the SD card shares it
    M5.Display.waitDMA();
    M5.Display.endWrite();
  }
  lv_display_flush_ready(d);
}

static void waitFlush(lv_display_t*) { M5.Display.waitDMA(); }

void displayBegin() {
  lv_display_t* d = lv_display_create(320, 240);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565_SWAPPED);
  lv_display_set_flush_cb(d, flush);
  const size_t bytes = 320 * 24 * 2;  // internal RAM is what Wi-Fi is short of
  bandOne = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  bandTwo = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!bandOne) {  // nothing can be drawn: start again rather than crash on the first frame
    Serial.println("no memory for the screen");
    ESP.restart();
  }
  lv_display_set_buffers(d, bandOne, bandTwo, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);  // a missing second is allowed
  lv_display_set_flush_wait_cb(d, waitFlush);
}

uint16_t* displayBand(int which) { return which ? bandTwo : bandOne; }
void displayForget() { sentRows.forget(); }
void uiPanelDrawn() { sentRows.forget(); }
void displaySendAll(bool all) { sendingAll = all; }

void displayNow() {
  lv_refr_now(nullptr);
  M5.Display.waitDMA();
}

void displayAside(uint16_t* into) {
  aside = into;
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
  aside = nullptr;
}

void displayCopy(uint16_t* into) {
  capture = into;
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
  lv_refr_now(nullptr);
  capture = nullptr;
}

DisplayRows displayRows() {
  DisplayRows rows = {rowsDrawn, rowsSent};
  rowsDrawn = rowsSent = 0;
  return rows;
}

DisplayRows displaySecond() {
  DisplayRows rows = {secondDrawn, secondSent};
  secondDrawn = secondSent = 0;
  return rows;
}

// Every frame is only a copy to the display, so this runs far smoother than redrawing would.
void displaySlide(const uint16_t* picture, int direction) {
  const uint32_t lasts = 160;
  uint32_t start = millis();
  M5.Display.startWrite();
  for (float p = 0; p < 1;) {
    p = min(1.0f, (millis() - start + 12) / (float)lasts);
    float eased = 1 - (1 - p) * (1 - p) * (1 - p);
    int shown = max(1, (int)(eased * 320));
    M5.Display.pushImage(direction > 0 ? 320 - shown : shown - 320, 0, 320, 240, (const lgfx::swap565_t*)picture);
    fxBuzzPoll();
  }
  M5.Display.endWrite();
  sentRows.forget();
}
