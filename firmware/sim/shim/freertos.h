// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly's few tasks as threads, so that a Lua app runs beside the screen as it does on the device.
#pragma once
#include <stdint.h>
#include <string.h>

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

typedef void* TaskHandle_t;
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef uint32_t TickType_t;
#define pdTRUE 1
#define pdPASS 1
#define pdFALSE 0
#define portMAX_DELAY 0xFFFFFFFF
#define pdMS_TO_TICKS(ms) (ms)
#define tskKERNEL_VERSION_NUMBER "emulator"
#define configMAX_TASK_NAME_LEN 16

struct SimLock {
  std::mutex m;
  std::condition_variable changed;
  int count = 0;
  std::recursive_timed_mutex recursive;
};
typedef SimLock* SemaphoreHandle_t;
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return new SimLock(); }
inline SemaphoreHandle_t xSemaphoreCreateMutex() {
  SimLock* s = new SimLock();
  s->count = 1;
  return s;
}
inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutex() { return new SimLock(); }
inline int xSemaphoreTake(SemaphoreHandle_t s, TickType_t ticks) {
  std::unique_lock<std::mutex> held(s->m);
  auto ready = [s] { return s->count > 0; };
  if (ticks == portMAX_DELAY) s->changed.wait(held, ready);
  else if (!s->changed.wait_for(held, std::chrono::milliseconds(ticks), ready)) return pdFALSE;
  s->count--;
  return pdTRUE;
}
inline int xSemaphoreGive(SemaphoreHandle_t s) {
  { std::lock_guard<std::mutex> held(s->m); s->count = 1; }
  s->changed.notify_one();
  return pdTRUE;
}
inline int xSemaphoreTakeRecursive(SemaphoreHandle_t s, TickType_t ticks) {
  if (ticks == portMAX_DELAY) {
    s->recursive.lock();
    return pdTRUE;
  }
  return s->recursive.try_lock_for(std::chrono::milliseconds(ticks)) ? pdTRUE : pdFALSE;
}
inline int xSemaphoreGiveRecursive(SemaphoreHandle_t s) {
  s->recursive.unlock();
  return pdTRUE;
}

struct portMUX_TYPE {
  std::mutex m;
};
#define portMUX_INITIALIZER_UNLOCKED {}
inline void portENTER_CRITICAL(portMUX_TYPE* mux) { mux->m.lock(); }
inline void portEXIT_CRITICAL(portMUX_TYPE* mux) { mux->m.unlock(); }

struct SimQueue {
  std::mutex m;
  std::deque<std::string> items;
  size_t size, room;
};
typedef SimQueue* QueueHandle_t;
inline QueueHandle_t xQueueCreate(size_t room, size_t size) {
  SimQueue* q = new SimQueue();
  q->room = room, q->size = size;
  return q;
}
inline int xQueueSend(QueueHandle_t q, const void* item, TickType_t) {
  std::lock_guard<std::mutex> held(q->m);
  if (q->items.size() >= q->room) return pdFALSE;
  q->items.emplace_back((const char*)item, q->size);
  return pdTRUE;
}
inline int xQueueReceive(QueueHandle_t q, void* item, TickType_t) {
  std::lock_guard<std::mutex> held(q->m);
  if (q->items.empty()) return pdFALSE;
  memcpy(item, q->items.front().data(), q->size);
  q->items.pop_front();
  return pdTRUE;
}

inline void vTaskDelay(TickType_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline void vTaskDelete(TaskHandle_t) {}
inline int xTaskCreatePinnedToCore(void (*run)(void*), const char*, uint32_t, void* with, UBaseType_t, TaskHandle_t* made, int) {
  std::thread(run, with).detach();
  if (made) *made = (void*)2;
  return pdPASS;
}
inline TaskHandle_t xTaskGetHandle(const char*) { return nullptr; }
inline TaskHandle_t xTaskGetCurrentTaskHandle() { return (void*)1; }
inline TaskHandle_t xTaskGetCurrentTaskHandleForCPU(int) { return (void*)1; }
inline int xTaskGetAffinity(TaskHandle_t) { return 0; }
inline UBaseType_t uxTaskPriorityGet(TaskHandle_t) { return 1; }
inline UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }
inline const char* pcTaskGetName(TaskHandle_t) { return "loop"; }
