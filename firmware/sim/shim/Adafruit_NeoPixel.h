// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The side lights: what the firmware shows on them is kept for the browser to draw.
#pragma once
#include <Arduino.h>
#define NEO_GRB 0
#define NEO_KHZ800 0
extern uint32_t simLights[10];
class Adafruit_NeoPixel {
  uint32_t set[10] = {};
  uint16_t count;
  uint8_t brightness = 255;

 public:
  Adafruit_NeoPixel(uint16_t n, int, int = 0) : count(n < 10 ? n : 10) {}
  void begin() {}
  void show() {
    for (int i = 0; i < count; i++) {
      uint32_t c = set[i];
      simLights[i] = ((c >> 16 & 255) * brightness / 255) << 16 | ((c >> 8 & 255) * brightness / 255) << 8 | (c & 255) * brightness / 255;
    }
  }
  void clear() { memset(set, 0, sizeof(set)); }
  void setBrightness(uint8_t b) { brightness = b; }
  void setPixelColor(uint16_t i, uint32_t c) { if (i < count) set[i] = c; }
  void setPixelColor(uint16_t i, uint8_t r, uint8_t g, uint8_t b) { setPixelColor(i, Color(r, g, b)); }
  uint32_t getPixelColor(uint16_t i) const { return i < count ? set[i] : 0; }
  void fill(uint32_t c = 0, uint16_t from = 0, uint16_t n = 0) { for (int i = from; i < (n ? from + n : count); i++) setPixelColor(i, c); }
  uint16_t numPixels() const { return count; }
  bool canShow() { return true; }
  static uint32_t Color(uint8_t r, uint8_t g, uint8_t b) { return (uint32_t)r << 16 | (uint32_t)g << 8 | b; }
  static uint32_t ColorHSV(uint16_t hue, uint8_t s = 255, uint8_t v = 255) {
    float h = hue / 65536.0f * 6, f = h - (int)h, p = v * (255 - s) / 255.0f, q = v * (255 - s * f) / 255.0f, t = v * (255 - s * (1 - f)) / 255.0f;
    float r[6] = {(float)v, q, p, p, t, (float)v}, g[6] = {t, (float)v, (float)v, q, p, p}, b[6] = {p, p, t, (float)v, (float)v, q};
    int i = (int)h % 6;
    return Color(r[i], g[i], b[i]);
  }
  static uint32_t gamma32(uint32_t c) { return c; }
  static uint8_t gamma8(uint8_t c) { return c; }
};
