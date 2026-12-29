// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/lamps.h"

#include <Arduino.h>
#include <driver/rmt.h>

#include "hal/board.h"

using lamp::Lamp;

static const rmt_channel_t CHANNEL = RMT_CHANNEL_0;
static const int BITS = lamp::COUNT * 24;
static const uint32_t SEND_MS = 4, DRAW_EVERY = 2;  // 250 sends a second, 125 drawings
static LampDraw draw = nullptr;
static TaskHandle_t task = nullptr;
static volatile bool dark = true;
static volatile uint32_t took = 0;

static void send(const Lamp* lamps, unsigned frame) {
  static rmt_item32_t items[BITS];  // the hardware reads it while the task sleeps
  rmt_item32_t* item = items;
  for (int i = 0; i < lamp::COUNT; i++)
    for (float part : {lamps[i].g, lamps[i].r, lamps[i].b}) {
      uint8_t value = lamp::step(part * 255, frame + i);  // each at its own turn, so they never all step together
      for (int bit = 7; bit >= 0; bit--, item++) {
        bool one = value >> bit & 1;  // in 50 ns: 0.8 on and 0.45 off, or 0.4 and 0.85
        item->level0 = 1, item->duration0 = one ? 16 : 8;
        item->level1 = 0, item->duration1 = one ? 9 : 17;
      }
    }
  rmt_write_items(CHANNEL, items, BITS, false);
}

static void run(void*) {
  Lamp lamps[lamp::COUNT];
  TickType_t next = xTaskGetTickCount();
  for (unsigned frame = 0;; frame++) {
    uint32_t began = micros();
    bool on = frame % DRAW_EVERY || draw(lamps);
    if (frame % DRAW_EVERY == 0) took = micros() - began;
    if (!on) {
      for (Lamp& l : lamps) l = Lamp();
      send(lamps, 0);
      dark = true;
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      dark = false;
      next = xTaskGetTickCount();
    }
    send(lamps, frame);
    vTaskDelayUntil(&next, pdMS_TO_TICKS(SEND_MS));
  }
}

void lampsBegin(LampDraw what) {
  if (task || !board::LED_COUNT) return;
  draw = what;
  rmt_config_t config = RMT_DEFAULT_CONFIG_TX((gpio_num_t)board::LED_PIN, CHANNEL);
  config.clk_div = 4;        // 50 ns
  config.mem_block_num = 4;  // room for all of them, so a send needs no help half way
  if (rmt_config(&config) != ESP_OK || rmt_driver_install(CHANNEL, 0, 0) != ESP_OK) return;
  dark = false;
  if (xTaskCreatePinnedToCore(run, "lamps", 3072, nullptr, 3, &task, 0) != pdPASS) task = nullptr, dark = true;
}

void lampsWake() {
  if (task) xTaskNotifyGive(task);
}
uint32_t lampsMicros() { return took; }
bool lampsDark() { return dark; }
