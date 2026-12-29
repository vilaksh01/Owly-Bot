// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "script/script.h"

#include <HTTPClient.h>
#include <M5Unified.h>
#include <esp_system.h>
#include <SD.h>
#include <WiFiClientSecure.h>
#include <atomic>

#include "apps/apps.h"
#include "net/ble.h"
#include "hal/fx.h"
#include "net/net.h"
#include "core/state.h"
#include "core/settings.h"
#include "core/store.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}
#include "hal/power.h"

static const char* FOLDER = "/owly/scripts";
static const char* APP_FOLDER = "/owly/apps";
static const size_t MEMORY_LIMIT = 1024 * 1024, BODY_LIMIT = 4096, LOG_LIMIT = 900;

static std::atomic<bool> running{false}, stopping{false};
static String name, code, output;
static SemaphoreHandle_t answered, logLock;
static size_t used = 0;

// An app's screen and finger. The script draws into `canvas`; flip() hands it over in `front`.
static M5Canvas* canvas = nullptr;
static uint16_t* front = nullptr;
static SemaphoreHandle_t frameLock;
static bool isApp = false;
static std::atomic<bool> fresh{false}, visible{false}, down{false}, tapped{false}, pressed{false};
static std::atomic<int> fingerX{0}, fingerY{0}, tapX{0}, tapY{0};

// ---------------------------------------------------------------- work handed to loop()
enum class Do : uint8_t { Show, Note, Media, Clipboard, Action, Read, Write, Battery };

// Sounds, buzzes, lights and the motion sensor never make a script wait: loop() may be busy
// sending the last frame, and waiting for it on every frame halves an app's speed.
struct Effect {
  enum Kind : uint8_t { Tone, Buzz, Light } kind;
  uint32_t x, y;
};
static QueueHandle_t effects;
static std::atomic<bool> awakeWanted{false}, tiltWanted{false};
static std::atomic<float> tiltX{0}, tiltY{0}, tiltZ{1};
static void effect(Effect::Kind kind, uint32_t x, uint32_t y = 0) {
  Effect e{kind, x, y};
  xQueueSend(effects, &e, 0);  // a script making noise faster than it can play loses some
}
static struct {
  std::atomic<bool> waiting;  // set last, so the other core sees the rest first
  Do what;
  String a, b;
  uint32_t x, y;
  int number;
} job;

static void ask(Do what, const String& a = "", const String& b = "", uint32_t x = 0, uint32_t y = 0) {
  job.what = what, job.a = a, job.b = b, job.x = x, job.y = y, job.number = 0;
  job.waiting = true;
  xSemaphoreTake(answered, portMAX_DELAY);
}

static String dataPath(const String& file) {  // scripts keep their files in one folder
  String clean = file;
  clean.replace("/", "_");
  clean.replace("..", "_");
  return "/owly/data/" + clean.substring(0, 40);
}

// The script that started by itself: whether it may start again.
static volatile bool background = false, gaveWay = false;
static bool startupDone = false;  // it ended, failed or was stopped: not again until restart
static bool start(const char* folder, const String& file, bool app);

// Starts the chosen script a few seconds after power on, or after what displaced it has ended.
static void pollStartup() {
  static uint32_t idleFrom = 0;
  if (!cfg.startup[0] || startupDone || running) {
    idleFrom = 0;
    return;
  }
  esp_reset_reason_t why = esp_reset_reason();
  if (why == ESP_RST_PANIC || why == ESP_RST_TASK_WDT || why == ESP_RST_INT_WDT || why == ESP_RST_WDT) return;
  if (!idleFrom) idleFrom = millis() | 1;
  if (millis() - idleFrom < 3000) return;
  idleFrom = 0;
  if (start(FOLDER, cfg.startup, false)) background = true;
  else startupDone = true;
}

void scriptPoll() {
  pollStartup();
  Effect e;
  while (xQueueReceive(effects, &e, 0) == pdTRUE) {
    if (e.kind == Effect::Tone) fxTone(e.x, e.y);
    else if (e.kind == Effect::Buzz) fxBuzz(e.x);
    else fxLight(e.x, e.y);
  }
  if (awakeWanted.exchange(false)) stayAwake();
  static uint32_t sampled = 0;
  if (tiltWanted && millis() - sampled >= 15) {  // the sensor shares its wires with the touch screen
    sampled = millis();
    tiltWanted = false;
    float x = 0, y = 0, z = 1;
    M5.Imu.getAccel(&x, &y, &z);
    tiltX = x, tiltY = y, tiltZ = z;
  }
  if (!job.waiting) return;
  switch (job.what) {
    case Do::Show: toast(plain(job.a, 40), plain(job.b, 160), 0x7C5CFF), alert(Alert::Soft); break;
    case Do::Note: addEvent("Script", job.a, job.b, 0x7C5CFF); break;
    case Do::Media: bleMedia(job.x); break;
    case Do::Clipboard: bleText(job.a); break;
    case Do::Action: bleAction(job.a.c_str()); break;
    case Do::Battery: job.number = batteryPercent(); break;
    case Do::Read: {
      File f = storeReady() ? SD.open(dataPath(job.a)) : File();
      job.number = (bool)f;
      job.b = "";
      while (f && f.available() && job.b.length() < BODY_LIMIT) job.b += (char)f.read();
      if (f) f.close();
      break;
    }
    case Do::Write: {
      if (storeReady()) SD.mkdir("/owly/data");
      job.number = storeReady() && storeWrite(dataPath(job.a), std::string(job.b.c_str(), job.b.length()));
      break;
    }
  }
  job.waiting = false;
  xSemaphoreGive(answered);
}

static void say(const String& line) {
  xSemaphoreTake(logLock, portMAX_DELAY);
  output += line + "\n";
  if (output.length() > LOG_LIMIT) output.remove(0, output.length() - LOG_LIMIT);
  xSemaphoreGive(logLock);
}

// ---------------------------------------------------------------- the owly table
static uint32_t number(lua_State* L, int i, uint32_t otherwise = 0) {
  return (uint32_t)(lua_Integer)luaL_optnumber(L, i, otherwise);
}
static int l_print(lua_State* L) {
  int count = lua_gettop(L);
  luaL_Buffer line;
  luaL_buffinit(L, &line);
  for (int i = 1; i <= count; i++) {
    if (i > 1) luaL_addstring(&line, "  ");
    luaL_tolstring(L, i, nullptr);
    luaL_addvalue(&line);
  }
  luaL_pushresult(&line);
  say(lua_tostring(L, -1));
  return 0;
}
static int l_show(lua_State* L) {
  const char *title = luaL_checkstring(L, 1), *body = luaL_optstring(L, 2, "");
  ask(Do::Show, title, body);
  return 0;
}
static int l_note(lua_State* L) {
  const char *title = luaL_checkstring(L, 1), *body = luaL_optstring(L, 2, "");
  ask(Do::Note, title, body);
  return 0;
}
static int l_tone(lua_State* L) {
  effect(Effect::Tone, number(L, 1, 880), number(L, 2, 120));
  return 0;
}
static int l_buzz(lua_State* L) {
  effect(Effect::Buzz, number(L, 1, 80));
  return 0;
}
static int l_light(lua_State* L) {
  effect(Effect::Light, number(L, 1), number(L, 2, 1000));
  return 0;
}
static int l_wait(lua_State* L) {
  uint32_t ms = number(L, 1, 100), from = millis();
  while (!stopping && millis() - from < ms) vTaskDelay(pdMS_TO_TICKS(min<uint32_t>(ms - (millis() - from), 20)));
  if (stopping) return luaL_error(L, "stopped");
  return 0;
}
static int l_media(lua_State* L) {
  static const char* const names[] = {"play", "next", "prev", "mute", "quieter", "louder", nullptr};
  static const uint16_t codes[] = {0xCD, 0xB5, 0xB6, 0xE2, 0xEA, 0xE9};
  ask(Do::Media, "", "", codes[luaL_checkoption(L, 1, "play", names)]);
  return 0;
}
static int l_clipboard(lua_State* L) {
  ask(Do::Clipboard, luaL_checkstring(L, 1));
  return 0;
}
static int l_action(lua_State* L) {  // runs on the computer: see the bridge's actions.json
  ask(Do::Action, luaL_checkstring(L, 1));
  return 0;
}
static int l_battery(lua_State* L) {
  ask(Do::Battery);
  lua_pushinteger(L, job.number);
  return 1;
}
static int l_time(lua_State* L) {
  String t = timeNow();
  lua_pushstring(L, t.c_str());
  return 1;
}
static int l_millis(lua_State* L) {
  lua_pushinteger(L, (lua_Integer)millis());
  return 1;
}
static int l_tilt(lua_State* L) {
  tiltWanted = true;  // the latest reading, taken by loop()
  lua_pushnumber(L, tiltX.load()), lua_pushnumber(L, tiltY.load()), lua_pushnumber(L, tiltZ.load());
  return 3;
}
static int l_read(lua_State* L) {
  ask(Do::Read, luaL_checkstring(L, 1));
  if (!job.number) return 0;
  lua_pushlstring(L, job.b.c_str(), job.b.length());
  return 1;
}
static int l_write(lua_State* L) {
  const char *file = luaL_checkstring(L, 1), *text = luaL_checkstring(L, 2);
  ask(Do::Write, file, text);
  lua_pushboolean(L, job.number);
  return 1;
}
static int l_online(lua_State* L) {
  lua_pushboolean(L, netOnline());
  return 1;
}

// get(url) and post(url, body, type) return the status code and up to 4 KB of the reply.
static int web(lua_State* L, bool post) {
  const char* address = luaL_checkstring(L, 1);
  const char* sending = post ? luaL_optstring(L, 2, "") : "";
  const char* type = post ? luaL_optstring(L, 3, "application/json") : "";
  if (!netOnline()) return luaL_error(L, "join a Wi-Fi network first");
  if (strncmp(address, "http", 4)) return luaL_error(L, "bad address");
  String url = address, body = sending;
  WiFiClient plainClient;
  WiFiClientSecure secure;
  secure.setInsecure();  // no certificate store on the device
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(url.startsWith("https") ? (WiFiClient&)secure : plainClient, url))
    return luaL_error(L, "bad address");
  if (post) http.addHeader("Content-Type", type);
  int status = post ? http.POST(body) : http.GET();
  String reply;
  if (status > 0) {
    WiFiClient* stream = http.getStreamPtr();
    int left = http.getSize();
    uint32_t last = millis();
    while (!stopping && reply.length() < BODY_LIMIT && left != 0 && millis() - last < 3000) {
      if (stream->available()) {
        reply += (char)stream->read();
        if (left > 0) left--;
        last = millis();
      } else if (!stream->connected()) {
        break;
      } else {
        vTaskDelay(2);
      }
    }
  }
  http.end();
  lua_pushinteger(L, status);
  lua_pushlstring(L, reply.c_str(), reply.length());
  return 2;
}
static int l_get(lua_State* L) { return web(L, false); }
static int l_post(lua_State* L) { return web(L, true); }

// ---------------------------------------------------------------- drawing, for apps
static M5Canvas& screen(lua_State* L) {
  if (!isApp || !canvas) luaL_error(L, "drawing works in apps: put the file in /owly/apps");
  return *canvas;
}
// Far-off numbers would keep the drawing code busy for a very long time.
static int at(lua_State* L, int i, int otherwise = 0) {
  lua_Number v = luaL_optnumber(L, i, otherwise);
  return v > 2000 ? 2000 : v < -2000 ? -2000 : v == v ? (int)v : 0;
}
static uint32_t colour(lua_State* L, int i, uint32_t otherwise = 0xFFFFFF) { return number(L, i, otherwise) & 0xFFFFFF; }

static int l_cls(lua_State* L) {
  screen(L).fillScreen(colour(L, 1, 0));
  return 0;
}
static int l_fill(lua_State* L) {
  M5Canvas& c = screen(L);
  c.fillRoundRect(at(L, 1), at(L, 2), at(L, 3), at(L, 4), constrain(at(L, 6), 0, 100), colour(L, 5));
  return 0;
}
static int l_box(lua_State* L) {
  M5Canvas& c = screen(L);
  c.drawRoundRect(at(L, 1), at(L, 2), at(L, 3), at(L, 4), constrain(at(L, 6), 0, 100), colour(L, 5));
  return 0;
}
static int l_disc(lua_State* L) {
  M5Canvas& c = screen(L);
  c.fillCircle(at(L, 1), at(L, 2), constrain(at(L, 3), 0, 400), colour(L, 4));
  return 0;
}
static int l_circle(lua_State* L) {
  M5Canvas& c = screen(L);
  c.drawCircle(at(L, 1), at(L, 2), constrain(at(L, 3), 0, 400), colour(L, 4));
  return 0;
}
static int l_tri(lua_State* L) {  // a filled triangle: three points and a colour
  M5Canvas& c = screen(L);
  c.fillTriangle(at(L, 1), at(L, 2), at(L, 3), at(L, 4), at(L, 5), at(L, 6), colour(L, 7));
  return 0;
}
static int l_line(lua_State* L) {
  M5Canvas& c = screen(L);
  int x1 = at(L, 1), y1 = at(L, 2), x2 = at(L, 3), y2 = at(L, 4), width = constrain(at(L, 6, 1), 1, 40);
  uint32_t ink = colour(L, 5);
  if (width == 1) {
    c.drawLine(x1, y1, x2, y2, ink);
    return 0;
  }
  // Two triangles and round ends. The smoothed wide line takes about 6 ms each, far too slow
  // for anything that moves.
  float dx = x2 - x1, dy = y2 - y1, length = sqrtf(dx * dx + dy * dy), half = width / 2.0f;
  if (length > 0) {
    int ox = lroundf(-dy / length * half), oy = lroundf(dx / length * half);
    c.fillTriangle(x1 + ox, y1 + oy, x1 - ox, y1 - oy, x2 - ox, y2 - oy, ink);
    c.fillTriangle(x1 + ox, y1 + oy, x2 - ox, y2 - oy, x2 + ox, y2 + oy, ink);
  }
  c.fillCircle(x1, y1, width / 2, ink);
  c.fillCircle(x2, y2, width / 2, ink);
  return 0;
}
static int l_text(lua_State* L) {  // text(x, y, words, colour, size 1-4, centred)
  M5Canvas& c = screen(L);
  static const lgfx::IFont* const fonts[] = {&fonts::DejaVu12, &fonts::DejaVu18, &fonts::DejaVu24, &fonts::DejaVu40};
  const char* text = luaL_checkstring(L, 3);
  int x = at(L, 1), y = at(L, 2), size = constrain(at(L, 5, 2), 1, 4);
  uint32_t ink = colour(L, 4);
  bool centred = lua_toboolean(L, 6);
  c.setFont(fonts[size - 1]);
  c.setTextColor(ink);
  c.setTextDatum(centred ? middle_center : top_left);
  c.drawString(String(text).substring(0, 200).c_str(), x, y);
  return 0;
}
static int l_flip(lua_State* L) {  // show what was drawn
  M5Canvas& c = screen(L);
  static uint32_t last = 0;
  while (!stopping && !visible) vTaskDelay(pdMS_TO_TICKS(50));
  while (!stopping && millis() - last < 33) vTaskDelay(1);  // no faster than the screen can show
  if (stopping) return luaL_error(L, "stopped");
  last = millis();
  xSemaphoreTake(frameLock, portMAX_DELAY);
  memcpy(front, c.getBuffer(), APP_W * APP_H * 2);  // already in the byte order the panel takes
  fresh = true;
  xSemaphoreGive(frameLock);
  return 0;
}
static int point(lua_State* L, int x, int y) {
  lua_pushinteger(L, x), lua_pushinteger(L, y);
  return 2;
}
static int l_touch(lua_State* L) { return down ? point(L, fingerX, fingerY) : 0; }
static int l_tapped(lua_State* L) {  // once for each new touch, however quick
  if (!tapped) return 0;
  tapped = false;
  return point(L, tapX, tapY);
}
static int l_button(lua_State* L) {
  lua_pushboolean(L, pressed);
  pressed = false;
  return 1;
}
static int l_awake(lua_State* L) {
  awakeWanted = true;
  return 0;
}

static const luaL_Reg OWLY[] = {
    {"cls", l_cls},     {"fill", l_fill},       {"box", l_box},            {"disc", l_disc},     {"circle", l_circle},
    {"line", l_line},   {"tri", l_tri},       {"text", l_text},       {"flip", l_flip},          {"touch", l_touch},   {"tapped", l_tapped},
    {"button", l_button}, {"awake", l_awake},
    {"show", l_show},   {"note", l_note},       {"tone", l_tone},          {"buzz", l_buzz},     {"light", l_light},
    {"wait", l_wait},   {"media", l_media},     {"clipboard", l_clipboard}, {"action", l_action}, {"battery", l_battery},
    {"time", l_time},   {"millis", l_millis},   {"tilt", l_tilt},          {"read", l_read},     {"write", l_write},
    {"online", l_online}, {"get", l_get},       {"post", l_post},          {nullptr, nullptr}};

// ---------------------------------------------------------------- running
static void* memory(void*, void* ptr, size_t was, size_t wanted) {
  if (!ptr) was = 0;
  if (!wanted) {
    free(ptr);
    used -= was;
    return nullptr;
  }
  if (used - was + wanted > MEMORY_LIMIT) return nullptr;
  void* p = ps_realloc(ptr, wanted);
  if (p) used += wanted - was;
  return p;
}

// Separate from the running script's memory: a check can happen while one runs.
static void* scratch(void*, void* ptr, size_t, size_t wanted) {
  if (wanted) return ps_realloc(ptr, wanted);
  free(ptr);
  return nullptr;
}

String scriptCheck(const String& file, const char* source, size_t length) {
  lua_State* L = lua_newstate(scratch, nullptr);
  if (!L) return String();
  String problem;
  if (luaL_loadbufferx(L, source, length, ("=" + file).c_str(), "t") != LUA_OK) problem = lua_tostring(L, -1);
  lua_close(L);
  return problem;
}

static void watch(lua_State* L, lua_Debug*) {  // every few thousand instructions
  static uint32_t yielded = 0;
  if (millis() - yielded > 40) {
    vTaskDelay(1);  // a busy loop must not starve the rest of the core
    yielded = millis();
  }
  if (stopping) {
    lua_sethook(L, watch, LUA_MASKCOUNT, 1);  // so that pcall in a loop cannot swallow it
    luaL_error(L, "stopped");
  }
}

static void task(void*) {
  used = 0;
  lua_State* L = lua_newstate(memory, nullptr);
  if (L) {
    static const luaL_Reg libraries[] = {{LUA_GNAME, luaopen_base},
                                         {LUA_TABLIBNAME, luaopen_table},
                                         {LUA_STRLIBNAME, luaopen_string},
                                         {LUA_MATHLIBNAME, luaopen_math},
                                         {LUA_COLIBNAME, luaopen_coroutine},
                                         {LUA_UTF8LIBNAME, luaopen_utf8}};
    for (auto& library : libraries) {
      luaL_requiref(L, library.name, library.func, 1);
      lua_pop(L, 1);
    }
    // dofile and loadfile would read the card from this task; load would accept compiled code,
    // which can break out of the sandbox.
    for (const char* banned : {"dofile", "loadfile", "load"}) {
      lua_pushnil(L);
      lua_setglobal(L, banned);
    }
    lua_register(L, "print", l_print);
    luaL_newlib(L, OWLY);
    lua_setglobal(L, "owly");
    lua_sethook(L, watch, LUA_MASKCOUNT, 2000);
    if (luaL_loadbufferx(L, code.c_str(), code.length(), ("=" + name).c_str(), "t") != LUA_OK || lua_pcall(L, 0, 0, 0) != LUA_OK)
      say(stopping ? String("Stopped") : String(lua_tostring(L, -1)));
    else
      say("Finished");  // not "Done": that is the name of the key below it
    lua_close(L);
  } else {
    say("Not enough memory");
  }
  code = "";
  Serial.printf("script: %s ended, %u bytes of stack never used\n", name.c_str(), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  if (background && !gaveWay) startupDone = true;
  running = false;
  vTaskDelete(nullptr);
}

// Something else wants to run: stop the background script, serving it while it winds down.
static bool clear() {
  if (!running) return true;
  if (!background) return false;
  gaveWay = true;
  stopping = true;
  uint32_t from = millis();
  while (running && millis() - from < 1000) scriptPoll(), delay(5);
  return !running;
}

static bool start(const char* folder, const String& file, bool app) {
  if (!storeReady() || !clear()) return false;
  background = gaveWay = false;
  std::string text;
  if (!storeRead(String(folder) + "/" + file, text)) return false;
  code = text.c_str();
  name = file;
  output = "";
  stopping = false;
  isApp = app;
  fresh = down = tapped = pressed = false;
  if (app) canvas->fillScreen(0);
  running = true;
  if (xTaskCreatePinnedToCore(task, "lua", 10 * 1024, nullptr, 1, nullptr, 0) != pdPASS) {
    running = false;
    say("Not enough memory to start");
    return false;
  }
  return true;
}

bool scriptRun(const String& file) { return start(FOLDER, file, false); }

bool scriptRunApp(const String& file) {
  if (running && !background) return false;
  if (!canvas) {  // two pictures in external memory, made when the first app is opened
    canvas = new M5Canvas(&M5.Display);
    canvas->setPsram(true);
    canvas->setColorDepth(16);
    front = (uint16_t*)ps_malloc(APP_W * APP_H * 2);
    if (!front || !canvas->createSprite(APP_W, APP_H)) {
      delete canvas;
      canvas = nullptr;
      free(front);
      front = nullptr;
      return false;
    }
  }
  return start(APP_FOLDER, file, true);
}

bool scriptIsApp() { return isApp; }
bool scriptFrame(uint16_t* to) {
  if (!fresh) return false;
  xSemaphoreTake(frameLock, portMAX_DELAY);
  memcpy(to, front, APP_W * APP_H * 2);
  fresh = false;
  xSemaphoreGive(frameLock);
  return true;
}
void scriptTouch(int x, int y, bool isDown) {
  if (isDown && !down) tapX = x, tapY = y, tapped = true;
  fingerX = x, fingerY = y, down = isDown;
}
void scriptPress() { pressed = true; }
void scriptVisible(bool v) { visible = v; }

void scriptStop() { stopping = true; }
bool scriptInBackground() { return running && background; }
bool scriptIsStartup(const String& file) { return file.length() && file == cfg.startup; }
void scriptSetStartup(const String& file) {
  if (background && running) stopping = true, gaveWay = true;
  strlcpy(cfg.startup, file.c_str(), sizeof(cfg.startup));
  settingsSave();
  startupDone = false;
}
bool scriptRunning() { return running; }
String scriptName() { return name; }
String scriptLog() {
  xSemaphoreTake(logLock, portMAX_DELAY);
  String copy = output;
  xSemaphoreGive(logLock);
  return copy;
}

static int list(const char* folder, String* names, int most) {
  int n = 0;
  File dir = storeReady() ? SD.open(folder) : File();
  for (File f = dir ? dir.openNextFile() : File(); f && n < most; f = dir.openNextFile()) {
    String file = f.name();
    if (f.isDirectory() || !file.endsWith(".lua") || file.startsWith(".")) continue;
    int at = n++;  // kept in alphabetical order: the card lists them in the order they were made
    while (at > 0 && strcasecmp(names[at - 1].c_str(), file.c_str()) > 0) names[at] = names[at - 1], at--;
    names[at] = file;
  }
  return n;
}
int scriptList(String* names, int most) { return list(FOLDER, names, most); }
int scriptApps(String* files, int most) { return list(APP_FOLDER, files, most); }

static const char* const EXAMPLES[][2] = {
    {"hello.lua", R"(-- A greeting: banner, chime and lights.
owly.light(0x7020FF, 1200)
owly.tone(880, 120) owly.wait(140) owly.tone(1320, 180)
owly.show("Hello", "Battery " .. owly.battery() .. "%  " .. owly.time())
)"},
    {"rainbow.lua", R"(-- Side lights through the colours. Stop it from the Scripts screen.
local colours = {0xFF1030, 0xFF7000, 0xF0F000, 0x00F050, 0x00E0C0, 0x1060FF, 0x7020FF}
for round = 1, 5 do
  for _, c in ipairs(colours) do
    owly.light(c, 500)
    owly.wait(350)
  end
end
owly.light(0, 0)
)"},
    {"tilt.lua", R"(-- Tilt left or right: the lights change colour. Runs for 20 seconds.
local stop = owly.millis() + 20000
while owly.millis() < stop do
  local x = owly.tilt()
  owly.light(x > 0.25 and 0x1060FF or x < -0.25 and 0xFF7000 or 0x00F050, 300)
  owly.wait(100)
end
)"},
    {"web.lua", R"(-- Needs Wi-Fi: join a network first. Change the address to your own webhook.
local status, reply = owly.get("http://example.com")
print("status", status)
print(reply:sub(1, 200))
)"},
};

static const char* const APP_EXAMPLES[][2] = {
    {"bounce.lua", R"(-- owly:bundled 3 (delete this line to keep your own changes)
-- icon: ball
-- Tilt Owly to roll the ball.
local x, y, vx, vy = 160, 105, 0, 0
local function wall(p, v, low, high)
  if p < low or p > high then
    if math.abs(v) > 2 then owly.buzz(20) end
    return math.max(low, math.min(high, p)), -v * 0.7
  end
  return p, v
end
while true do
  local ax, ay = owly.tilt()
  vx, vy = (vx - ax * 0.9) * 0.98, (vy + ay * 0.9) * 0.98
  x, vx = wall(x + vx, vx, 14, 306)
  y, vy = wall(y + vy, vy, 14, 196)
  owly.cls(0x101014)
  owly.disc(x, y, 14, 0xFF5A1F)
  owly.flip()
  owly.awake()
end
)"},
    {"sketch.lua", R"(-- owly:bundled 5 (delete this line to keep your own changes)
-- icon: palette
-- Draw with your finger. Pick a colour or the eraser; Clear or the right circle starts again.
local paper, bar = 0x101014, 0x1C1C22
local colours = {0xFFFFFF, 0xFF5A1F, 0x32D74B, 0x0A84FF, 0xFFD60A}
local eraser = #colours + 1
local pick, lx, ly = 1, nil, nil
local function tools()
  owly.fill(0, 170, 320, 40, bar, 0)
  for i = 1, eraser do
    local x = i < eraser and 34 * i - 10 or 204
    if i == pick then owly.disc(x, 190, 17, 0x6B6B74) end
    if i < eraser then
      owly.disc(x, 190, 12, colours[i])
    else
      owly.fill(x - 11, 182, 22, 16, 0xFF8FA3, 4)
      owly.fill(x - 11, 182, 8, 16, 0xF4F4F6, 3)
    end
  end
  owly.text(276, 190, "Clear", 0xFFFFFF, 2, true)
end
local function fresh()
  owly.cls(paper)
  tools()
end
fresh()
while true do
  local tx, ty = owly.tapped()
  if tx and ty >= 170 then
    if tx < 177 then pick = math.max(1, math.min(#colours, (tx - 7) // 34 + 1)) tools()
    elseif tx < 232 then pick = eraser tools()
    else fresh() end
  end
  local x, y = owly.touch()
  if not x or y >= 170 then
    lx, ly = nil, nil
  else
    if pick == eraser then
      owly.line(lx or x, ly or y, x, y, paper, 24)
      if y > 154 then tools() end
    else
      owly.line(lx or x, ly or y, x, y, colours[pick], 6)
    end
    lx, ly = x, y
  end
  if owly.button() then fresh() end
  owly.flip()
end
)"},
    {"dice.lua", R"(-- owly:bundled 4 (delete this line to keep your own changes)
-- icon: dice
-- A die that tumbles, bounces and settles. Tap it, or press the right circle.
local sin, cos, pi, abs = math.sin, math.cos, math.pi, math.abs
local COS, SIN = {}, {}
for k = 1, 6 do COS[k], SIN[k] = cos(k * pi / 3), sin(k * pi / 3) end
local function cross(a, b) return {a[2]*b[3]-a[3]*b[2], a[3]*b[1]-a[1]*b[3], a[1]*b[2]-a[2]*b[1]} end
-- rotate v about the unit axis k by angle t
local function turn(v, k, t)
  local c, s = cos(t), sin(t)
  local d = (k[1]*v[1] + k[2]*v[2] + k[3]*v[3]) * (1 - c)
  local x = cross(k, v)
  return {v[1]*c + x[1]*s + k[1]*d, v[2]*c + x[2]*s + k[2]*d, v[3]*c + x[3]*s + k[3]*d}
end
-- each face: which way it looks, its two edges, and where its spots sit
local faces = {
  {n={0,0,1},  u={1,0,0},  v={0,1,0},  spots={{0,0}}},
  {n={1,0,0},  u={0,0,-1}, v={0,1,0},  spots={{-1,-1},{1,1}}},
  {n={0,1,0},  u={1,0,0},  v={0,0,-1}, spots={{-1,-1},{0,0},{1,1}}},
  {n={0,-1,0}, u={1,0,0},  v={0,0,1},  spots={{-1,-1},{1,-1},{-1,1},{1,1}}},
  {n={-1,0,0}, u={0,0,1},  v={0,1,0},  spots={{-1,-1},{1,-1},{0,0},{-1,1},{1,1}}},
  {n={0,0,-1}, u={-1,0,0}, v={0,1,0},  spots={{-1,-1},{1,-1},{-1,0},{1,0},{-1,1},{1,1}}}}
-- turning that brings each face to the front
local front = {{{0,1,0},0}, {{0,1,0},-pi/2}, {{1,0,0},pi/2}, {{1,0,0},-pi/2}, {{0,1,0},pi/2}, {{0,1,0},pi}}

local function draw(value, axis, spin, cx, cy, height, label)
  local function place(p)
    p = turn(p, front[value][1], front[value][2])  -- result to the front
    p = turn(p, axis, spin)                        -- the tumble, gone when it settles
    p = turn(p, {0,1,0}, -0.42)                    -- look from a little to the side
    p = turn(p, {1,0,0}, 0.42)                     -- and from above
    return p
  end
  -- one rotation for the whole frame, so each point is only a few multiplications
  local X, Y, Z = place({1,0,0}), place({0,1,0}), place({0,0,1})
  local function screen(x, y, z)
    local px = x*X[1] + y*Y[1] + z*Z[1]
    local py = x*X[2] + y*Y[2] + z*Z[2]
    local k = 33 * 5 / (5 - (x*X[3] + y*Y[3] + z*Z[3]))
    return cx + px*k, cy - height - py*k
  end
  owly.cls(0x101014)
  local wide = math.max(26, 90 - height)
  owly.fill(cx - wide/2, cy + 48, wide, 10, 0x000000, 5)  -- shadow
  for i, f in ipairs(faces) do
    local n = place(f.n)
    if n[3] > 0.05 then
      local light = math.max(0, n[1]*-0.35 + n[2]*0.55 + n[3]*0.76)
      local g = math.floor(150 + 100 * light)
      local shade = g * 0x10000 + g * 0x100 + math.min(255, g + 6)
      local function at(u, v)
        return screen(f.n[1] + f.u[1]*u + f.v[1]*v, f.n[2] + f.u[2]*u + f.v[2]*v,
                      f.n[3] + f.u[3]*u + f.v[3]*v)
      end
      local ax, ay = at(-1,-1)
      local bx, by = at(1,-1)
      local qx, qy = at(1,1)
      local dx, dy = at(-1,1)
      owly.tri(ax, ay, bx, by, qx, qy, shade)
      owly.tri(ax, ay, qx, qy, dx, dy, shade)
      owly.line(ax, ay, bx, by, 0x6B6B74, 3) owly.line(bx, by, qx, qy, 0x6B6B74, 3)
      owly.line(qx, qy, dx, dy, 0x6B6B74, 3) owly.line(dx, dy, ax, ay, 0x6B6B74, 3)
      -- a face's own two edges on screen: each dot then costs a little arithmetic, not a
      -- fresh projection of every point, which was most of each frame
      local ox, oy = at(0, 0)
      local ux, uy = at(1, 0)
      local vx, vy = at(0, 1)
      ux, uy, vx, vy = ux - ox, uy - oy, vx - ox, vy - oy
      local ink = i == 1 and 0xE0301E or 0x14141A
      local r = i == 1 and 0.27 or 0.19
      for _, s in ipairs(f.spots) do
        local mx = ox + s[1]*0.54*ux + s[2]*0.54*vx
        local my = oy + s[1]*0.54*uy + s[2]*0.54*vy
        local px, py = mx + r*ux, my + r*uy
        for k = 1, 6 do
          local c, d = COS[k] * r, SIN[k] * r
          local nx, ny = mx + c*ux + d*vx, my + c*uy + d*vy
          owly.tri(mx, my, px, py, nx, ny, ink)
          px, py = nx, ny
        end
      end
    end
  end
  owly.text(160, 190, label, 0x8A8A93, 2, true)
  owly.flip()
end

local function roll()
  local value = math.random(6)
  local a = {math.random() - 0.5, math.random() - 0.5, math.random() * 0.4}
  local len = math.sqrt(a[1]^2 + a[2]^2 + a[3]^2) + 0.001
  local axis = {a[1]/len, a[2]/len, a[3]/len}
  local turns = (math.random(2) == 1 and 1 or -1) * (4 + math.random() * 2) * pi
  local from = math.random(2) == 1 and -90 or 90
  local start, last = owly.millis(), 1
  while true do
    local p = math.min(1, (owly.millis() - start) / 1500)
    local left = 1 - p
    local hop = cos(p * pi * 3.5)
    if (hop < 0) ~= (last < 0) then
      owly.tone(220 + math.floor(left * 200), 18)
      owly.buzz(15 + math.floor(left * 30))
    end
    last = hop
    draw(value, axis, turns * left^3, 160 + from * left^2, 92, abs(hop) * 45 * left^2, "")
    owly.awake()
    if p >= 1 then break end
  end
  draw(value, axis, 0, 160, 92, 0, "You rolled " .. value)
  owly.tone(880, 90)
  return value
end

math.randomseed(owly.millis())
draw(5, {0,1,0}, 0, 160, 92, 0, "Tap to roll")
while true do
  if owly.tapped() or owly.button() then
    roll()
    owly.tapped()  -- a tap during the roll does not start another
  end
  owly.wait(30)
end
)"},
};

// The number in "-- owly:bundled N" on a file's first line, or 0.
static int bundled(const String& firstLine) {
  return firstLine.startsWith("-- owly:bundled ") ? firstLine.substring(16).toInt() : 0;
}

// Fills a new folder. Later, only replaces a file that still says it is an older bundled one:
// what you have edited or deleted stays that way.
static void writeExamples(const char* folder, const char* const examples[][2], int count) {
  bool made = !SD.exists(folder);
  if (made) SD.mkdir(folder);
  for (int i = 0; i < count; i++) {
    String path = String(folder) + "/" + examples[i][0];
    if (!made) {
      File old = SD.open(path);
      if (!old) continue;  // deleted: it stays deleted
      bool empty = !old.size();  // nothing of yours to lose, so it is put back
      int have = empty ? 0 : bundled(old.readStringUntil('\n'));
      old.close();
      if (!empty && (!have || have >= bundled(String(examples[i][1]).substring(0, 24)))) continue;
    }
    storeWrite(path, examples[i][1]);
  }
}

void scriptBegin() {
  answered = xSemaphoreCreateBinary();
  effects = xQueueCreate(16, sizeof(Effect));
  logLock = xSemaphoreCreateMutex();
  frameLock = xSemaphoreCreateMutex();
  if (!storeReady()) return;
  writeExamples(FOLDER, EXAMPLES, sizeof(EXAMPLES) / sizeof(*EXAMPLES));
  writeExamples(APP_FOLDER, APP_EXAMPLES, sizeof(APP_EXAMPLES) / sizeof(*APP_EXAMPLES));
}
