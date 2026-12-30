// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/panel.h"

#include <M5Unified.h>

const lgfx::IFont* canvasFont(int size) {
  static const lgfx::IFont* const FONTS[] = {&fonts::DejaVu12, &fonts::DejaVu18, &fonts::DejaVu24, &fonts::DejaVu40};
  return FONTS[constrain(size, 1, 4) - 1];
}

namespace panel {

void light(uint8_t level) { M5.Display.setBrightness(level); }
void sleep() { M5.Display.sleep(); }
void wake() { M5.Display.wakeup(); }
bool inverted() { return M5.Display.getInvert(); }
void invert(bool on) { M5.Display.invertDisplay(on); }

void open() { M5.Display.startWrite(); }
bool isOpen() { return M5.Display.getStartCount(); }
void close() { M5.Display.endWrite(); }

void send(int x, int y, int w, int h, const uint16_t* pixels) {
  M5.Display.pushImageDMA(x, y, w, h, (const lgfx::swap565_t*)pixels);
}
void wait() { M5.Display.waitDMA(); }
void settle() { M5.Display.waitDisplay(); }
void push(int x, int y, int w, int h, const uint16_t* pixels) {
  M5.Display.pushImage(x, y, w, h, (const lgfx::swap565_t*)pixels);
}

void read(int x, int y, int w, int h, uint16_t* pixels) {
  M5.Display.readRect(x, y, w, h, (lgfx::swap565_t*)pixels);
}
void readForComputer(int x, int y, int w, int h, uint16_t* pixels) {
  M5.Display.readRect(x, y, w, h, (lgfx::rgb565_t*)pixels);
}

Surface& surface() { return M5.Display; }

static lgfx::Bus_SPI* bus() {
  return static_cast<lgfx::Bus_SPI*>(static_cast<lgfx::Panel_Device*>(M5.Display.getPanel())->getBus());
}
uint32_t speed() { return bus()->config().freq_write; }
void setSpeed(uint32_t hz) {
  auto config = bus()->config();
  config.freq_write = hz;
  bus()->config(config);
}

}  // namespace panel
