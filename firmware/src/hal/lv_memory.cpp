// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Where LVGL keeps its screen objects: the external RAM. A screen is hundreds of small pieces,
// and left to the C library the small ones land in internal RAM, which Wi-Fi and Bluetooth need.
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <lvgl.h>
#include <string.h>

#include "core/small_blocks.h"

static const uint32_t OUTSIDE = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
static const size_t POOL = 256 * 1024;  // when it is full, or there is none, the system's allocator takes over
static SmallBlocks blocks;
static portMUX_TYPE gate = portMUX_INITIALIZER_UNLOCKED;

extern "C" {
void lv_mem_init(void) { blocks.begin(heap_caps_malloc(POOL, OUTSIDE), POOL); }
void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void*, size_t) { return nullptr; }
void lv_mem_remove_pool(lv_mem_pool_t) {}
void* lv_malloc_core(size_t size) {
  portENTER_CRITICAL(&gate);
  void* p = blocks.take(size);
  portEXIT_CRITICAL(&gate);
  return p ? p : heap_caps_malloc_prefer(size, 2, OUTSIDE, MALLOC_CAP_DEFAULT);
}
void lv_free_core(void* p) {
  if (!blocks.owns(p)) return heap_caps_free(p);
  portENTER_CRITICAL(&gate);
  blocks.give(p);
  portEXIT_CRITICAL(&gate);
}
void* lv_realloc_core(void* p, size_t size) {
  if (!p) return lv_malloc_core(size);
  if (!blocks.owns(p)) return heap_caps_realloc_prefer(p, size, 2, OUTSIDE, MALLOC_CAP_DEFAULT);
  size_t room = blocks.room(p);
  if (size <= room) return p;  // styles grow a few bytes at a time, and mostly fit where they are
  void* bigger = lv_malloc_core(size);
  if (!bigger) return nullptr;
  memcpy(bigger, p, room);
  lv_free_core(p);
  return bigger;
}
void lv_mem_monitor_core(lv_mem_monitor_t*) {}
lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
}
