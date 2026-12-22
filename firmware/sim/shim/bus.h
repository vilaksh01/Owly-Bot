// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The screen's wiring has no meaning here: enough of it for the USB bench commands to compile.
#pragma once
#include <M5GFX.h>
namespace lgfx {
inline namespace v1 {
struct Bus_SPI : public IBus {
  struct config_t { uint32_t freq_write = 40000000; };
  config_t config() const { return config_t(); }
  void config(const config_t&) {}
};
}
}
