// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Messages from a computer, made up by libFuzzer and given to the whole firmware, with every page drawing what came of
// them. The memory and arithmetic checks stop it at the first mistake. test/fuzz/run.py builds and runs it.
//
// An input is lines: a message, a page to turn to ("7"), or "-" for the computer going away.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <stdlib.h>

#include <chrono>
#include <random>
#include <string>
#include <thread>

#include "core/state.h"
#include "services/protocol.h"
#include "ui/app.h"
#include "ui/ui.h"

void setup();
void loop();
void simCard(const char* folder);
void simType(const char* line);

// Time passes as fast as the loop asks for it, and a little with every look, since an animation waits by looking. Other
// tasks sleep for real, or they would never rest.
static std::atomic<uint32_t> now{1};
static const std::thread::id mainThread = std::this_thread::get_id();
uint32_t simMillis() {
  static uint8_t looks = 0;
  if (std::this_thread::get_id() == mainThread && ++looks % 16 == 0) now++;
  return now;
}
void simDelay(uint32_t ms) {
  if (std::this_thread::get_id() == mainThread) now += ms;
  else std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

static void pass(uint32_t ms) {
  for (uint32_t until = now + ms; (int32_t)(until - now) > 0; now += 50) loop();
}

static const uint16_t LAPTOP = 0xFFFE;  // the computer hardware.cpp pretends is connected

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  setenv("SDL_VIDEODRIVER", "dummy", 0);
  setenv("SDL_AUDIODRIVER", "dummy", 0);
  simCard(getenv("OWLY_SIM_CARD"));
  setup();
  pass(5000);  // the start picture
  simType("touch 39 210");  // skip the welcome
  pass(2000);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::string all((const char*)data, size);
  // What the one before left behind goes, so that an input breaks it by itself or not at all.
  protocolDisconnected(LAPTOP);
  st.noteCount = st.unread = 0;
  for (Usage& u : st.usage) u = Usage();
  for (size_t at = 0; at < all.size();) {
    size_t end = std::min(all.find('\n', at), all.size());
    std::string line = all.substr(at, end - at);
    at = end + 1;
    if (line == "-") protocolDisconnected(LAPTOP);
    else if (!line.empty() && line.size() <= 2 && isdigit(line[0])) uiShowPage(atoi(line.c_str()) % PAGE_COUNT);
    else protocolLine(LAPTOP, String(line));
  }
  pass(100);
  return 0;
}

// ---- making inputs up
// Changing bytes mostly makes text that is no longer JSON, which is refused at the door. So three times in four, one
// value of one message becomes something awkward, and the message stays a message.
extern "C" size_t LLVMFuzzerMutate(uint8_t* data, size_t size, size_t most);

static void putAwkward(JsonVariant value, std::mt19937& dice) {
  static const char* const TEXTS[] = {"", " ", "\n", "%s%n", "running", "waiting", "done", "failed", "limit", "gone", "desktop",
                                      "../../x.lua", "\xF0\x9F\xA6\x89", "\xF0\x9F", "\xEF\xBF\xBD", "Gr\xC3\xB6\xC3\x9F" "e", "0"};
  static const double NUMBERS[] = {0, -1, 1, 2, 3, 7, 8, 14, 24, 99, 100, 101, 127, 128, 255, 256, 32767, 65535, 65536, 2147483647.0,
                                   -2147483648.0, 4294967295.0, 4294967296.0, 1e19, -1e19, 1e38, 1e300, -1e300, 0.5, -0.0001};
  switch (dice() % 8) {
    case 0: case 1: case 2: value.set(NUMBERS[dice() % (sizeof(NUMBERS) / sizeof(*NUMBERS))]); break;
    case 3: case 4: value.set(TEXTS[dice() % (sizeof(TEXTS) / sizeof(*TEXTS))]); break;
    case 5: value.set(std::string(1 + dice() % 600, "aW\xC3 9"[dice() % 5])); break;  // long, of narrow, wide or broken letters
    case 6: value.set((dice() % 2) == 0); break;
    default: value.clear();
  }
}

static void changeOne(JsonVariant value, std::mt19937& dice, int depth = 0) {
  size_t n = value.size();
  if (!n || depth > 4) return putAwkward(value, dice);
  size_t at = dice() % n;
  if (JsonObject object = value.as<JsonObject>()) {
    for (JsonPair pair : object)
      if (!at--) return changeOne(pair.value(), dice, depth + 1);
  } else if (JsonArray list = value.as<JsonArray>()) {
    if (dice() % 3) return changeOne(list[at], dice, depth + 1);
    JsonDocument copy;
    copy.set(list[at]);
    for (int more = dice() % 40; more > 0; more--) list.add(copy);  // more of them than there is room for
  }
}

extern "C" size_t LLVMFuzzerCustomMutator(uint8_t* data, size_t size, size_t most, unsigned seed) {
  std::mt19937 dice(seed);
  std::string all((const char*)data, size);
  size_t open = all.find('{', size ? dice() % size : 0);
  if (open == std::string::npos) open = all.find('{');
  if (open == std::string::npos || dice() % 4 == 0) return LLVMFuzzerMutate(data, size, most);
  size_t from = all.rfind('\n', open) + 1, to = std::min(all.find('\n', open), all.size());
  JsonDocument message;
  if (deserializeJson(message, all.substr(from, to - from))) return LLVMFuzzerMutate(data, size, most);
  for (int times = 1 + dice() % 3; times > 0; times--) changeOne(message.as<JsonVariant>(), dice);
  std::string changed;
  serializeJson(message, changed);
  if (dice() % 3 == 0) all.insert(to, "\n" + changed);  // after the one it came from
  else all.replace(from, to - from, changed);
  if (all.size() > most) return LLVMFuzzerMutate(data, size, most);
  memcpy(data, all.data(), all.size());
  return all.size();
}
