// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/play.h"
#include "hal/board.h"

#include <ArduinoJson.h>
#include <M5Unified.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <Preferences.h>
#include <SD.h>
#include <esp_mac.h>
#include <nvs.h>

#include "hal/fx.h"
#include "core/pointer.h"
#include "core/store.h"

static bool active = false;
bool playModeActive() { return active; }

// ---------------------------------------------------------------- separate pairings per mode
// The Bluetooth stack keeps every bond in one place. Each mode gets its own copy, so pairing
// a laptop as a game pad cannot overwrite the keys it uses for your messages and agents.
static void copyNamespace(const char* from, const char* to) {
  nvs_handle_t in, out;
  if (nvs_open(to, NVS_READWRITE, &out) != ESP_OK) return;
  nvs_erase_all(out);
  if (nvs_open(from, NVS_READONLY, &in) == ESP_OK) {
    for (nvs_iterator_t it = nvs_entry_find(NVS_DEFAULT_PART_NAME, from, NVS_TYPE_BLOB); it; it = nvs_entry_next(it)) {
      nvs_entry_info_t info;
      nvs_entry_info(it, &info);
      size_t n = 0;
      if (nvs_get_blob(in, info.key, nullptr, &n) != ESP_OK) continue;
      void* data = malloc(n);
      if (data && nvs_get_blob(in, info.key, data, &n) == ESP_OK) nvs_set_blob(out, info.key, data, n);
      free(data);
    }
    nvs_close(in);
  }
  nvs_commit(out);
  nvs_close(out);
}

void playModeBoot() {
  Preferences p;
  p.begin("owlymode", false);
  active = p.getBool("play", false);
  bool bondsArePlay = p.getBool("bonds", false);
  if (active != bondsArePlay) {
    copyNamespace("nimble_bond", bondsArePlay ? "bond_play" : "bond_main");
    copyNamespace(active ? "bond_play" : "bond_main", "nimble_bond");
    p.putBool("bonds", active);
  }
  p.end();
}

void playModeSwitch(bool on) {
  Preferences p;
  p.begin("owlymode", false);
  p.putBool("play", on);
  p.end();
  M5.Display.fillScreen(TFT_BLACK);  // the screen is about to go blank: better than a frozen picture
  delay(150);
  ESP.restart();
}

// ---------------------------------------------------------------- the three things we can be
static uint8_t REPORT_MAP[] = {
    // 1: game pad, 16 buttons and two sticks
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x01, 0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x10, 0x81, 0x02, 0x05, 0x01, 0x15, 0x81, 0x25, 0x7F, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32,
    0x09, 0x35, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, 0xC0,
    // 2: keyboard
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x02, 0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x75, 0x08, 0x95, 0x01, 0x81, 0x01, 0x19, 0x00, 0x29, 0x65, 0x15, 0x00,
    0x25, 0x65, 0x75, 0x08, 0x95, 0x06, 0x81, 0x00, 0xC0,
    // 3: mouse
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x03, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01, 0x05, 0x01,
    0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0};

static NimBLEServer* server;
static NimBLECharacteristic *pad, *keyboard, *mouse;
static volatile bool connected = false;
struct Named {
  char name[32];
  int object;  // -1: work it out from the name
};
static QueueHandle_t names;  // games sent by a computer's bridge

class PlayServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, NimBLEConnInfo& info) override {
    NimBLEDevice::startSecurity(info.getConnHandle());
    s->updateConnParams(info.getConnHandle(), 6, 12, 0, 400);  // 7.5 to 15 ms: quick to react
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    connected = false;
    NimBLEDevice::startAdvertising();
  }
  void onAuthenticationComplete(NimBLEConnInfo& info) override { connected = info.isEncrypted(); }
};

class GameNameCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    NimBLEAttValue v = c->getValue();
    JsonDocument d;
    if (deserializeJson(d, v.data(), v.size())) return;
    if (strcmp(d["cmd"] | "", "game")) return;
    Named game = {};
    strlcpy(game.name, d["name"] | "", sizeof(game.name));
    game.object = d["object"] | -1;
    xQueueSend(names, &game, 0);
  }
};

void playBegin() {
  names = xQueueCreate(2, sizeof(Named));
  static char name[24];
  snprintf(name, sizeof(name), "Owly Play %s", board::unitTag());
  NimBLEDevice::init(name);
  uint8_t mac[6], address[6];
  esp_read_mac(mac, ESP_MAC_BT);
  for (int i = 0; i < 6; i++) address[i] = mac[5 - i];  // little endian
  address[0] ^= 0x5A;
  address[5] |= 0xC0;  // a "random static" address: to hosts this is a different device
  NimBLEDevice::setOwnAddr(address);
  NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM);
  NimBLEDevice::setSecurityAuth(true, false, true);  // bond, no code to type: pick it and play
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  server = NimBLEDevice::createServer();
  server->setCallbacks(new PlayServerCb());
  NimBLEService* uart = server->createService("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
  uart->createCharacteristic("6e400002-b5a3-f393-e0a9-e50e24dcca9e",
                             NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC)
      ->setCallbacks(new GameNameCb());
  NimBLEHIDDevice* hid = new NimBLEHIDDevice(server);
  hid->setManufacturer("Owly");
  hid->setPnp(0x02, 0x303A, 0x4002, 0x0100);
  hid->setHidInfo(0x00, 0x01);
  hid->setReportMap(REPORT_MAP, sizeof(REPORT_MAP));
  pad = hid->getInputReport(1);
  keyboard = hid->getInputReport(2);
  mouse = hid->getInputReport(3);
  server->start();

  NimBLEAdvertisementData adv, rsp;
  adv.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  adv.addServiceUUID(NimBLEUUID((uint16_t)0x1812));
  adv.setAppearance(0x03C4);  // game pad
  rsp.setName(name);
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  a->enableScanResponse(true);
  a->setAdvertisementData(adv);
  a->setScanResponseData(rsp);
  a->start();
}

bool playConnected() { return connected; }

// ---------------------------------------------------------------- what are we playing?
static const char* const OBJECTS[] = {"Wheel", "Board", "Paddle", "Cue", "Runner", "Plane", "Mouse"};
static const char* const OUTPUTS[] = {"Game pad", "Keys", "Swipes", "Mouse"};
const char* playObjectName(PlayObject o) { return OBJECTS[(int)o]; }
const char* playOutputName(PlayOutput o) { return OUTPUTS[(int)o]; }

PlayObject playRecognise(const String& game) {
  static const struct {
    const char* word;
    PlayObject object;
  } words[] = {{"mouse", PlayObject::Mouse},     {"cursor", PlayObject::Mouse},   {"pointer", PlayObject::Mouse},
               {"skate", PlayObject::Board},     {"snowboard", PlayObject::Board}, {"surf", PlayObject::Runner},
               {"subway", PlayObject::Runner},   {"temple", PlayObject::Runner},   {"run", PlayObject::Runner},
               {"dash", PlayObject::Runner},     {"dino", PlayObject::Runner},     {"tennis", PlayObject::Paddle},
               {"ping", PlayObject::Paddle},     {"badminton", PlayObject::Paddle},{"cricket", PlayObject::Paddle},
               {"golf", PlayObject::Paddle},     {"baseball", PlayObject::Paddle}, {"snooker", PlayObject::Cue},
               {"pool", PlayObject::Cue},        {"billiard", PlayObject::Cue},    {"ball", PlayObject::Cue},
               {"carrom", PlayObject::Cue},      {"race", PlayObject::Wheel},      {"racing", PlayObject::Wheel},
               {"asphalt", PlayObject::Wheel},   {"kart", PlayObject::Wheel},      {"drive", PlayObject::Wheel},
               {"car", PlayObject::Wheel},       {"forza", PlayObject::Wheel},     {"speed", PlayObject::Wheel},
               {"truck", PlayObject::Wheel},     {"moto", PlayObject::Wheel},      {"flight", PlayObject::Plane},
               {"plane", PlayObject::Plane},     {"sky", PlayObject::Plane},       {"wing", PlayObject::Plane}};
  String g = game;
  g.toLowerCase();
  if (g.indexOf("subway") >= 0) return PlayObject::Runner;  // "Subway Surfers" is not surfing
  for (auto& w : words)
    if (g.indexOf(w.word) >= 0) return w.object;
  return PlayObject::Wheel;
}

static PlayObject object = PlayObject::Wheel;
static PlayOutput output = PlayOutput::Pad;
static String game;

PlayObject playObject() { return object; }
PlayOutput playOutput() { return output; }
String playGame() { return game; }

// What you chose for each game is remembered on the card.
static void remember() {
  if (!storeReady() || !game.length()) return;
  JsonDocument d;
  File f = SD.open("/owly/games.json");
  if (f) deserializeJson(d, f);
  f.close();
  d[game]["object"] = (int)object;
  d[game]["output"] = (int)output;
  std::string text;
  serializeJsonPretty(d, text);
  storeWrite("/owly/games.json", text);
}

static PlayOutput usualOutput(PlayObject o) {
  return o == PlayObject::Runner ? PlayOutput::Keys : o == PlayObject::Mouse ? PlayOutput::Mouse : PlayOutput::Pad;
}

void playSetGame(const String& name) {
  game = name;
  game.trim();
  object = playRecognise(game);
  output = usualOutput(object);
  if (storeReady() && SD.exists("/owly/games.json")) {
    File f = SD.open("/owly/games.json");
    JsonDocument d;
    if (f && !deserializeJson(d, f) && d[game].is<JsonObject>()) {
      object = (PlayObject)((d[game]["object"] | (int)object) % (int)PlayObject::COUNT);
      output = (PlayOutput)((d[game]["output"] | (int)output) % (int)PlayOutput::COUNT);
    }
    f.close();
  }
}

void playSetObject(PlayObject o) {
  object = o;
  output = usualOutput(o);
  remember();
}

void playSetOutput(PlayOutput o) {
  output = o;
  remember();
}

// ---------------------------------------------------------------- motion
static PlayState state;
static float restX = 0, restPitch = 0;
static bool centred = false, touching = false;
static uint32_t pulseUntil = 0, lastSample = 0, quietUntil = 0;
static Flick pulse = Flick::None;

const PlayState& playState() { return state; }
void playRecentre() { centred = false; }
void playTouch(bool down) {
  touching = down;
  state.scroll = down;
}

static float limit(float v) { return fmaxf(-1.0f, fminf(1.0f, v)); }

static void flick(Flick f, uint32_t now) {
  state.flick = pulse = f;
  state.flickAt = now;
  pulseUntil = now + 130;
  quietUntil = now + 320;  // ignore the hand coming back
  fxTap();
}

static void sense(uint32_t now) {
  float ax, ay, az, gx, gy, gz;
  M5.Imu.update();
  if (!M5.Imu.getAccel(&ax, &ay, &az) || !M5.Imu.getGyro(&gx, &gy, &gz)) return;

  float pitch = atan2f(az, ay);
  if (!centred) {  // however you are holding it now is "straight ahead"
    restX = ax;
    restPitch = pitch;
    centred = true;
  }
  float lean = atan2f(sinf(pitch - restPitch), cosf(pitch - restPitch));
  state.steer += (limit(-(ax - restX) / 0.5f) - state.steer) * 0.45f;  // smoothed, still quick
  state.tilt += (limit(lean / 0.6f) - state.tilt) * 0.45f;

  if (now < quietUntil || object == PlayObject::Mouse || output == PlayOutput::Mouse) return;  // a swing is a move there
  float g = sqrtf(ax * ax + ay * ay + az * az);
  bool swings = object == PlayObject::Paddle || object == PlayObject::Cue;
  if (swings) {
    if (g > 2.3f || (object == PlayObject::Paddle && fabsf(gy) > 330)) flick(Flick::Hit, now);
    return;
  }
  float x = fabsf(gx), y = fabsf(gy), z = fabsf(gz);
  if (fmaxf(x, fmaxf(y, z)) < 230) return;
  if (y >= x && y >= z) flick(gy > 0 ? Flick::Right : Flick::Left, now);
  else if (x >= z) flick(gx < 0 ? Flick::Up : Flick::Down, now);
  else if (object == PlayObject::Board) flick(gz > 0 ? Flick::SpinLeft : Flick::SpinRight, now);
}

// ---------------------------------------------------------------- output
enum { BTN_A = 1, BTN_B = 2, BTN_X = 8, BTN_Y = 16, BTN_LB = 64, BTN_RB = 128 };
enum { KEY_Z = 0x1D, KEY_X = 0x1B, KEY_Q = 0x14, KEY_E = 0x08, KEY_SPACE = 0x2C, KEY_RIGHT = 0x4F,
       KEY_LEFT = 0x50, KEY_DOWN = 0x51, KEY_UP = 0x52 };

static void send(NimBLECharacteristic* c, const uint8_t* data, size_t n, uint8_t* last) {
  if (!memcmp(data, last, n)) return;  // only changes
  memcpy(last, data, n);
  c->notify(data, n);
}

static void sendPad(uint32_t now) {
  uint16_t buttons = 0;
  float x = state.steer, y = -state.tilt, z = state.power;
  Flick f = now < pulseUntil ? pulse : Flick::None;
  if (state.a) buttons |= BTN_A;
  if (state.b) buttons |= BTN_B;
  if (touching) buttons |= BTN_X;
  if (object == PlayObject::Board) {
    y = 0;
    if (f == Flick::Up) buttons |= BTN_A;
    if (f == Flick::Down) buttons |= BTN_B;
    if (f == Flick::Left) buttons |= BTN_X;
    if (f == Flick::Right) buttons |= BTN_Y;
    if (f == Flick::SpinLeft) buttons |= BTN_LB;
    if (f == Flick::SpinRight) buttons |= BTN_RB;
  } else if (object == PlayObject::Runner) {
    x = f == Flick::Left ? -1 : f == Flick::Right ? 1 : 0;
    y = f == Flick::Up ? -1 : f == Flick::Down ? 1 : 0;
  } else if (f == Flick::Hit) {
    buttons |= BTN_A;
  } else if (object == PlayObject::Plane && f != Flick::None) {
    buttons |= BTN_Y;
  }
  uint8_t report[6] = {(uint8_t)buttons, (uint8_t)(buttons >> 8), (uint8_t)(int8_t)(x * 127),
                       (uint8_t)(int8_t)(y * 127), (uint8_t)(int8_t)(z * 127), 0};
  static uint8_t last[6];
  send(pad, report, sizeof(report), last);
}

static void sendKeys(uint32_t now) {
  uint8_t report[8] = {};
  int n = 2;
  auto key = [&](uint8_t code) {
    if (n < 8) report[n++] = code;
  };
  Flick f = now < pulseUntil ? pulse : Flick::None;
  bool drives = object == PlayObject::Wheel;
  if (object != PlayObject::Runner) {
    if (state.steer < -0.3f) key(KEY_LEFT);
    if (state.steer > 0.3f) key(KEY_RIGHT);
  }
  if (object == PlayObject::Plane) {
    if (state.tilt > 0.35f) key(KEY_UP);
    if (state.tilt < -0.35f) key(KEY_DOWN);
  }
  if (state.a) key(drives ? KEY_UP : KEY_SPACE);
  if (state.b) key(drives ? KEY_DOWN : KEY_X);
  if (touching) key(drives ? KEY_SPACE : KEY_Z);
  if (f == Flick::Up) key(object == PlayObject::Runner ? KEY_UP : KEY_SPACE);
  if (f == Flick::Down) key(KEY_DOWN);
  if (f == Flick::Left) key(object == PlayObject::Runner ? KEY_LEFT : KEY_Z);
  if (f == Flick::Right) key(object == PlayObject::Runner ? KEY_RIGHT : KEY_X);
  if (f == Flick::SpinLeft) key(KEY_Q);
  if (f == Flick::SpinRight) key(KEY_E);
  if (f == Flick::Hit) key(KEY_SPACE);
  static uint8_t last[8];
  send(keyboard, report, sizeof(report), last);
}

// A flick becomes press, drag, release: that is a swipe to a phone or a browser game.
static void sendSwipes(uint32_t now) {
  static int step = -1, dx = 0, dy = 0;
  static uint32_t seen = 0, lastStep = 0;
  static uint8_t lastButtons = 0;
  if (state.flickAt != seen) {
    seen = state.flickAt;
    Flick f = state.flick;
    dx = f == Flick::Left ? -28 : f == Flick::Right ? 28 : 0;
    dy = f == Flick::Up ? -28 : f == Flick::Down ? 28 : 0;
    if (dx || dy) step = 0;
  }
  if (step >= 0) {
    if (now - lastStep < 12) return;
    lastStep = now;
    bool drag = step < 7;
    uint8_t report[4] = {(uint8_t)(drag ? 1 : 0), (uint8_t)(int8_t)(drag ? dx : -dx),
                         (uint8_t)(int8_t)(drag ? dy : -dy), 0};  // drag, then glide back
    mouse->notify(report, sizeof(report));
    step = step >= 14 ? -1 : step + 1;
    return;
  }
  uint8_t buttons = (state.a ? 1 : 0) | (state.b ? 2 : 0) | (touching ? 1 : 0);
  if (buttons != lastButtons) {
    lastButtons = buttons;
    uint8_t report[4] = {buttons, 0, 0, 0};
    mouse->notify(report, sizeof(report));
  }
}

// Lean moves the pointer, the left key clicks, the right key right-clicks, and a finger on the
// screen turns the same lean into the wheel. Holding a key while leaning drags.
static void sendMouse(uint32_t now) {
  static uint32_t before = 0;
  static uint8_t lastButtons = 0;
  static float carryX = 0, carryY = 0, carryW = 0;
  float seconds = before ? fminf(0.05f, (now - before) / 1000.0f) : 0.01f;
  before = now;
  int dx = 0, dy = 0, wheel = 0;
  if (state.scroll) {
    wheel = pointerSteps(state.tilt, seconds, 14, carryW);  // forward is up, as on a wheel
    carryX = carryY = 0;
  } else {
    dx = pointerSteps(state.steer, seconds, 1100, carryX);
    dy = pointerSteps(-state.tilt, seconds, 1100, carryY);  // forward is up the screen
    carryW = 0;
  }
  uint8_t buttons = (state.b ? 1 : 0) | (state.a ? 2 : 0);
  if (!dx && !dy && !wheel && buttons == lastButtons) return;
  lastButtons = buttons;
  uint8_t report[4] = {buttons, (uint8_t)(int8_t)dx, (uint8_t)(int8_t)dy, (uint8_t)(int8_t)wheel};
  mouse->notify(report, sizeof(report));
}

void playPoll() {
  Named next;
  if (xQueueReceive(names, &next, 0) == pdTRUE) {
    playSetGame(next.name);
    if (next.object >= 0 && next.object < (int)PlayObject::COUNT) playSetObject((PlayObject)next.object);
  }

  uint32_t now = millis();
  if (now - lastSample < 9) return;
  lastSample = now;
  sense(now);

  bool right = M5.BtnC.isPressed(), left = M5.BtnA.isPressed();
  if (object == PlayObject::Cue) {  // hold to draw the cue back, let go to strike
    static bool drawing = false;
    if (right) {
      drawing = true;
      state.power = fminf(1.0f, state.power + 0.012f);
      right = false;
    } else if (drawing) {
      drawing = false;
      flick(Flick::Hit, now);
    } else if (now >= pulseUntil) {
      state.power = 0;
    }
  } else {
    state.power = 0;
  }
  state.a = right;
  state.b = left;

  if (!connected) return;
  if (output == PlayOutput::Pad) sendPad(now);
  else if (output == PlayOutput::Keys) sendKeys(now);
  else if (output == PlayOutput::Swipe) sendSwipes(now);
  else sendMouse(now);
}
