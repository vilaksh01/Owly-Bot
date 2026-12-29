// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/play.h"

#include <ArduinoJson.h>
#include <M5Unified.h>
#include <Preferences.h>
#include <SD.h>
#include <nvs.h>

#include "core/pointer.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/fx.h"
#include "net/ble.h"
#include "ui/ui.h"

static bool active = false;
bool playModeActive() { return active; }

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

static PlayObject object = PlayObject::Wheel;
static String game;

static void keep() {
  Preferences p;
  p.begin("owlymode", false);
  p.putUChar("object", (uint8_t)object);
  p.putString("game", game);
  p.end();
}

void playModeBoot() {
  Preferences p;
  p.begin("owlymode", false);
  // Older versions restarted into a second Bluetooth device and swapped pairings in: put the usual ones back.
  if (p.getUChar("set", p.getBool("bonds", false) ? 1 : 0)) copyNamespace("bond_main", "nimble_bond");
  p.putUChar("set", 0);
  p.remove("bonds");
  p.remove("play");
  p.remove("output");
  object = (PlayObject)(p.getUChar("object", 0) % (int)PlayObject::COUNT);
  game = p.getString("game", "");
  p.end();
}

// ---------------------------------------------------------------- what are we playing?
static const char* const OBJECTS[] = {"Wheel", "Board", "Paddle", "Cue", "Runner", "Plane", "Mouse"};
const char* playObjectName(PlayObject o) { return OBJECTS[(int)o]; }

PlayObject playRecognise(const String& called) {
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
  String g = called;
  g.toLowerCase();
  if (g.indexOf("subway") >= 0) return PlayObject::Runner;  // "Subway Surfers" is not surfing
  for (auto& w : words)
    if (g.indexOf(w.word) >= 0) return w.object;
  return PlayObject::Wheel;
}

PlayObject playObject() { return object; }
PlayOutput playOutput() {
  for (auto& d : st.devices)
    if (d.used && d.conn == st.target) return playOutputFor(object, d.phone);  // d.phone: an iPhone
  return playOutputFor(object, false);
}
String playGame() { return game; }

// What you chose for each game is remembered on the card.
static void remember() {
  if (!storeReady() || !game.length()) return;
  JsonDocument d;
  File f = SD.open("/owly/games.json");
  if (f) deserializeJson(d, f);
  f.close();
  d[game]["object"] = (int)object;
  std::string text;
  serializeJsonPretty(d, text);
  storeWrite("/owly/games.json", text);
}

static void release();

void playSetGame(const String& name) {
  release();  // what is held down means something else after a change
  game = name;
  game.trim();
  object = playRecognise(game);
  if (storeReady() && SD.exists("/owly/games.json")) {
    File f = SD.open("/owly/games.json");
    JsonDocument d;
    if (f && !deserializeJson(d, f) && d[game].is<JsonObject>())
      object = (PlayObject)((d[game]["object"] | (int)object) % (int)PlayObject::COUNT);
    f.close();
  }
  keep();
}

void playSetObject(PlayObject o) {
  release();
  object = o;
  keep();
  remember();
}

// ---------------------------------------------------------------- motion and touch
static PlayState state;
static float restX = 0, restPitch = 0;
static bool centred = false;
static uint32_t pulseUntil = 0, lastSample = 0, quietUntil = 0, clickUntil = 0;
static Flick pulse = Flick::None;
static bool screenLeft = false, screenRight = false, pullHeld = false;
static int wheelSteps = 0, padX = 0, padY = 0;

const PlayState& playState() { return state; }
bool playConnected() { return st.phone || st.computers; }
void playRecentre() { centred = false; }
void playTouch(bool down) { state.touch = down; }
void playMouse(bool left, bool right, int wheel, int dx, int dy) {
  static PadPointer pointer;
  screenLeft = left;
  screenRight = right;
  wheelSteps += wheel;
  state.scroll = wheel != 0;
  int stepsX, stepsY;
  pointer.move(dx, dy, millis(), stepsX, stepsY);
  // If the link stalls, a little is kept to send after it. More than that would leap when it comes back.
  padX = constrain(padX + stepsX, -400, 400);
  padY = constrain(padY + stepsY, -400, 400);
}
void playClick() { clickUntil = millis() + 40; }
void playPull(bool down) { pullHeld = down; }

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

  if (now < quietUntil || playOutput() == PlayOutput::Mouse) return;  // the mouse is moved by the finger
  float g = sqrtf(ax * ax + ay * ay + az * az);
  bool swings = object == PlayObject::Paddle || object == PlayObject::Cue;
  if (swings) {
    if (state.drawing) return;  // the shot is letting go, not a jolt while drawing back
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
// What goes into a game pad's report is in core/controller, where it is tested.
static uint8_t lastPad[PAD_REPORT];
static uint8_t lastButtons = 0;

static void sendPad(uint32_t now) {
  uint8_t report[PAD_REPORT];
  padReport(state, object, now < pulseUntil ? pulse : Flick::None, report);
  if (!memcmp(report, lastPad, sizeof(report))) return;  // only changes
  memcpy(lastPad, report, sizeof(report));
  blePad(report, sizeof(report));
}

// False when the radio had no room for it.
static bool point(uint8_t buttons, int dx, int dy, int wheel) {
  if (!bleMouse(buttons, (int8_t)dx, (int8_t)dy, (int8_t)wheel)) return false;
  lastButtons = buttons;
  return true;
}

// The mouse screen is a touchpad: a finger moves the pointer, a tap clicks, the strip turns the wheel.
static void sendMouse(uint32_t now) {
  int dx = max(-127, min(127, padX)), dy = max(-127, min(127, padY));
  int wheel = max(-20, min(20, wheelSteps));
  uint8_t buttons = (state.b || (int32_t)(clickUntil - now) > 0 ? 1 : 0) | (state.a ? 2 : 0);
  if (!dx && !dy && !wheel && buttons == lastButtons) return;
  if (!point(buttons, dx, dy, wheel)) return;  // tried again next time, so no movement or click is lost
  padX -= dx;  // a long swipe goes out over the next reports
  padY -= dy;
  wheelSteps = 0;
}

// With Swipes there is no pad to touch, so leaning aims the pointer.
static void aim(uint32_t now) {
  static uint32_t before = 0;
  static float carryX = 0, carryY = 0;
  float seconds = before ? fminf(0.05f, (now - before) / 1000.0f) : 0.01f;
  before = now;
  int dx = pointerSteps(state.steer, seconds, 1100, carryX);
  int dy = pointerSteps(-state.tilt, seconds, 1100, carryY);  // forward is up the screen
  uint8_t buttons = (state.b || state.touch ? 1 : 0) | (state.a ? 2 : 0);
  if (dx || dy || buttons != lastButtons) point(buttons, dx, dy, 0);
}

// Pool on a touch screen is a drag: put the pointer on the ball by leaning, hold Pull and the finger goes
// down and back, further the longer you hold; let go and it shoots.
static int pulled = 0;  // how far the finger on the other end is drawn back
static int swipe = -1;  // the step of the swipe being sent, or -1

static void sendPull(uint32_t now) {
  static uint32_t lastStep = 0;
  if (!state.drawing && !pulled) {
    aim(now);
    return;
  }
  if (now - lastStep < 12) return;
  lastStep = now;
  if (state.drawing) {
    int step = min(12, (int)(state.power * 240) - pulled);
    pulled += step;
    point(1, (int)(state.steer * 3), step, 0);
  } else {
    point(0, 0, 0, 0);  // let go where it is: that is the shot
    while (pulled > 0) {
      int step = min(120, pulled);
      point(0, 0, -step, 0);  // then back to where we aimed from
      pulled -= step;
    }
  }
}

// A flick becomes press, drag, release: that is a swipe to a phone or a browser game.
static void sendSwipes(uint32_t now) {
  if (object == PlayObject::Cue) {
    sendPull(now);
    return;
  }
  static int dx = 0, dy = 0;
  static uint32_t seen = 0, lastStep = 0;
  if (state.flickAt != seen) {
    seen = state.flickAt;
    if (flickDrag(state.flick, dx, dy)) swipe = 0;
  }
  if (swipe >= 0) {
    if (now - lastStep < 12) return;
    lastStep = now;
    bool drag = swipe < 7;
    point(drag ? 1 : 0, drag ? dx : -dx, drag ? dy : -dy, 0);  // drag, then glide back
    swipe = swipe >= 14 ? -1 : swipe + 1;
    return;
  }
  aim(now);
}

// Let go of everything: when playing stops, or a question or a call needs the screen.
static void release() {
  state = PlayState();
  screenLeft = screenRight = pullHeld = false;
  wheelSteps = padX = padY = 0;
  clickUntil = pulseUntil = 0;
  swipe = -1;
  while (pulled > 0) {  // a call mid pull must not take the shot: slide back before letting go
    int step = min(120, pulled);
    point(1, 0, -step, 0);
    pulled -= step;
  }
  if (lastButtons) point(0, 0, 0, 0);
  static const uint8_t still[PAD_REPORT] = {};
  if (memcmp(lastPad, still, sizeof(still))) {
    memcpy(lastPad, still, sizeof(still));
    blePad(still, sizeof(still));
  }
}

// A computer's bridge says which game is in front while we play.
static void tellBridges(bool on) {
  for (auto& d : st.devices)
    if (d.used && d.bridge) bleSend(d.conn, on ? "{\"cmd\":\"play\",\"on\":true}" : "{\"cmd\":\"play\",\"on\":false}");
}

void playModeSwitch(bool on) {
  release();
  active = on;
  centred = false;
  blePlay(on);
  tellBridges(on);
}

void playNextDevice() {
  int at = -1;
  for (int i = 0; i < MAX_DEVICES; i++)
    if (st.devices[i].used && st.devices[i].conn == st.target) at = i;
  for (int step = 1; step <= MAX_DEVICES; step++) {
    const Device& d = st.devices[(at + step + MAX_DEVICES) % MAX_DEVICES];
    if (!d.used || d.conn == st.target) continue;
    release();  // nothing stays held down on the one you leave
    if (active) blePlay(false);
    st.target = d.conn;
    if (active) blePlay(true);
    st.dirty = true;
    return;
  }
}

// A computer that connects, or comes back, while we play is told and answered quickly too.
static void follow() {
  static uint32_t told = 0;
  static uint16_t quick = 0;
  uint32_t bridges = 0;
  for (auto& d : st.devices)
    if (d.used && d.bridge) bridges = bridges * 31 + d.conn + 1;
  if (bridges != told) {
    told = bridges;
    tellBridges(true);
  }
  if (st.target != quick) {
    release();
    quick = st.target;
    blePlay(true);
  }
}

void playPoll() {
  uint32_t now = millis();
  if (now - lastSample < 9) return;
  lastSample = now;
  follow();
  // Answering a call or a question is not playing. Nor is the finger that answered it, until it lifts.
  static bool paused = false;
  bool away = !uiScreenOn() || uiCovered();
  if (away || paused) {
    paused = away || M5.Touch.getCount() || M5.BtnA.isPressed() || M5.BtnB.isPressed() || M5.BtnC.isPressed();
    release();
    return;
  }
  if (fxBuzzing()) quietUntil = now + 250;  // the motor shakes the sensor: that is not a swing
  if (playOutput() != PlayOutput::Mouse)
    sense(now);  // the mouse is all finger: leave the sensor, and its share of the bus, alone

  bool right = M5.BtnC.isPressed(), left = M5.BtnA.isPressed();
  if (object == PlayObject::Cue) {  // hold Pull (or the right circle) to draw back, twist for spin, let go
    if (right || pullHeld) {
      if (!state.drawing) state.power = state.spin = 0;
      state.drawing = true;
      state.power = fminf(1.0f, state.power + 0.009f);
      float gx, gy, gz;
      if (M5.Imu.getGyro(&gx, &gy, &gz)) state.spin = limit(state.spin - gz * 0.00015f);
      right = false;
    } else if (state.drawing) {
      state.drawing = false;
      flick(Flick::Hit, now);
    } else if (now >= pulseUntil) {
      state.power = state.spin = 0;
    }
  } else {
    state.drawing = false;
    state.power = state.spin = 0;
  }
  state.a = right || screenRight;
  state.b = left || screenLeft;

  if (!playConnected()) return;
  PlayOutput how = playOutput();
  if (how == PlayOutput::Pad) sendPad(now);
  else if (how == PlayOutput::Swipe) sendSwipes(now);
  else sendMouse(now);
}
