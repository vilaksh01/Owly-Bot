// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Where LVGL keeps its screen objects: the external RAM. A screen is hundreds of small pieces,
// and left to the C library the small ones land in internal RAM, which Wi-Fi and Bluetooth need.
#include <esp_heap_caps.h>
#include <lvgl.h>

static const uint32_t OUTSIDE = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

extern "C" {
void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void*, size_t) { return nullptr; }
void lv_mem_remove_pool(lv_mem_pool_t) {}
void* lv_malloc_core(size_t size) { return heap_caps_malloc_prefer(size, 2, OUTSIDE, MALLOC_CAP_DEFAULT); }
void* lv_realloc_core(void* p, size_t size) { return heap_caps_realloc_prefer(p, size, 2, OUTSIDE, MALLOC_CAP_DEFAULT); }
void lv_free_core(void* p) { heap_caps_free(p); }
void lv_mem_monitor_core(lv_mem_monitor_t*) {}
lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
}
