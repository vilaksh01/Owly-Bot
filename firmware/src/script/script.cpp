// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "script/script.h"
#include "script/examples.h"

#include <HTTPClient.h>
#include <M5Unified.h>
#include <esp_system.h>
#include <SD.h>
#include <WiFiClientSecure.h>
#include <atomic>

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
static void (*stayAwake)();  // given by scriptBegin()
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

void scriptBegin(void (*awake)()) {
  stayAwake = awake;
  answered = xSemaphoreCreateBinary();
  effects = xQueueCreate(16, sizeof(Effect));
  logLock = xSemaphoreCreateMutex();
  frameLock = xSemaphoreCreateMutex();
  if (!storeReady()) return;
  examplesWrite(FOLDER, APP_FOLDER);
}
