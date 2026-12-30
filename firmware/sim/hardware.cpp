// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Stand-ins for what needs a radio or a chip. The screen, the owl, the apps and the lights are the
// firmware's own code; here Bluetooth and Wi-Fi are simply absent, and the battery is full.
#include <Arduino.h>
#include <M5Unified.h>
#include <lvgl.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

#include "core/state.h"
#include "hal/beat.h"
#include "hal/board.h"
#include "hal/ota.h"
#include "hal/lamps.h"
#include "hal/power.h"
#include "hal/recorder.h"
#include "hal/volumes.h"
#include "net/ble.h"
#include "net/net.h"
#include "services/play.h"
#include "services/switch_off.h"
#include "services/web.h"

uint32_t simLights[lamp::COUNT];
static bool lampsLit = false;
static void showLamps(void* draw) {
  static lamp::Lamp lamps[lamp::COUNT];
  for (;; delay(8)) {
    lampsLit = ((LampDraw)draw)(lamps);
    for (int i = 0; i < lamp::COUNT; i++)
      simLights[i] = (uint32_t)(lamps[i].r * 255 + 0.5f) << 16 | (uint32_t)(lamps[i].g * 255 + 0.5f) << 8 | (uint32_t)(lamps[i].b * 255 + 0.5f);
  }
}
void lampsBegin(LampDraw draw) { xTaskCreatePinnedToCore(showLamps, "lamps", 0, (void*)draw, 1, nullptr, 0); }
void lampsWake() {}
uint32_t lampsMicros() { return 0; }
bool lampsDark() { return !lampsLit; }

// ---- messages (the device keeps these beside its Bluetooth code)
void addMessage(uint32_t uid, const String& app, const String& title, const String& body, uint32_t color, const String& at) {
  for (int i = min(st.noteCount, MAX_NOTES - 1); i > 0; i--) st.notes[i] = st.notes[i - 1];
  Note& n = st.notes[0];
  n.clearsOnPhone = false, n.fromPhone = false, n.source = "";
  n.uid = uid, n.app = app, n.title = title, n.body = body, n.color = color, n.at = at.length() ? at : String("now");
  if (st.noteCount < MAX_NOTES) st.noteCount++;
  st.dirty = true;
}
void addEvent(const String& who, const String& title, const String& body, uint32_t color) {
  static uint32_t next = LOCAL_IDS;
  addMessage(next++, who, title, body, color, "");
}

// ---- power and board
void powerBegin() {}
bool powerPoll(bool) { return false; }
int batteryPercent() { return 100; }
bool cableIn() { return true; }
bool charging() { return false; }
int batteryMillivolts() { return 0; }
int batteryMilliamps() { return 0; }
int powerWarning() { return -1; }
void powerOffNow(bool) {}
void powerRemember() {}
void powerReport(Stream&) {}
void powerRaw(Stream&) {}
namespace board {
void begin() { M5.begin(); }
int speed() { return 240; }
void setSpeed(int) {}
const char* unitTag() { return "EMU"; }
float chipTemperature() { return 35; }
void powerOff() {}
}

// ---- microphone and recordings
// A pretend microphone: with OWLY_SIM_BPM set, "Follow the beat" hears a steady beat. Without it, nothing
// is heard and the lights keep a groove of their own, as on a device with the switch off.
static uint32_t beatEvery = 0, beatFrom = 0;
void beatPoll(bool wanted) {
  const char* bpm = getenv("OWLY_SIM_BPM");
  uint32_t every = wanted && bpm && atoi(bpm) > 0 ? 60000 / atoi(bpm) : 0;
  if (every && !beatEvery) beatFrom = millis();
  beatEvery = every;
}
void beatYield() { beatEvery = 0; }
bool beatListening() { return beatEvery; }
float beatPulse(uint32_t now, uint32_t late) {
  if (!beatEvery) return -1;
  float age = (float)((now - beatFrom) % beatEvery) - late;
  return age < 0 ? 0 : expf(-age / 120.0f);
}
void beatBands(float& bass, float& treble, float& loud) {
  bass = treble = loud = 0;
  if (!beatEvery) return;
  uint32_t at = millis() - beatFrom;
  bass = 0.2f + 0.7f * expf(-(float)(at % beatEvery) / 160.0f);
  treble = 0.2f + 0.6f * expf(-(float)((at + beatEvery / 2) % beatEvery) / 110.0f);  // off the beat
  loud = 0.7f;
}
void beatReport(Print&) {}
bool micAnswers() { return false; }
void recorderPoll() {}
bool recStart() { return false; }
void recStop() {}
void recTogglePause() {}
bool recActive() { return false; }
bool recPaused() { return false; }
uint32_t recMillis() { return 0; }
uint8_t recLevel() { return 0; }
const char* recError() { return "No microphone here"; }
bool playStart(const String&) { return false; }
void playStop() {}
void playTogglePause() {}
bool playActive() { return false; }
bool playPaused() { return false; }
float playProgress() { return 0; }
uint32_t playTotalMillis() { return 0; }
uint32_t wavMillis(uint32_t size) { return size / 32; }

// ---- storage sizes
Volume volumeInside() {
  Volume v;
  v.present = v.binary = true, v.total = 16 << 20, v.used = 11 << 20;
  return v;
}
Volume volumeCard() {
  Volume v;
  v.present = true, v.total = 8ULL << 30, v.used = 1 << 20;
  return v;
}
String sizeLabel(uint64_t b, bool binary) {
  const double k = binary ? 1024 : 1000;
  if (b >= k * k * k) return String(b / (k * k * k), 1) + " GB";
  if (b >= k * k) return String(b / (k * k), 1) + " MB";
  return String((unsigned)(b / k)) + " KB";
}
String volumeSummary() { return "Internal 68%, SD 0%"; }
void volumesPoll() {}
void volumesWarm() {}

// ---- updates
static const String none;
bool updateStart(size_t) { return false; }
bool updateChunk(const uint8_t*, size_t) { return false; }
bool updateFinish() { return false; }
void updateCancel() {}
const String& updateProblem() { return none; }
bool updateOnCard() { return false; }
void updateFromCard() {}
bool updateWaiting() { return false; }
bool updateInstall() { return false; }
void updateDiscard() {}
bool updateRepaint() { return false; }
void updateConfirm() {}
void updateSelfCheck() {}

// ---- Bluetooth: a pretend laptop (whose messages are what the browser types) and a pretend phone
static bool radio = true;
void bleBegin(const BleEvents&) {
  Device& laptop = st.devices[0];
  laptop.used = laptop.bridge = laptop.media = true, laptop.conn = 0xFFFE, laptop.name = "Laptop";
  Device& phone = st.devices[1];
  phone.used = phone.phone = phone.media = true, phone.conn = 1, phone.name = "Phone";
  st.target = laptop.conn, st.computers = 1, st.phone = true;
  // A phone is what sets the clock, so the pretend one does.
  time_t now = time(nullptr);
  tm local;
  localtime_r(&now, &local);
  setClockEpoch(now + local.tm_gmtoff);
}
void blePoll() {}
void bleSend(uint16_t, const String&) {}
void bleDismiss(uint32_t) {}
void bleCall(bool) {}
void bleForgetAll() {}
int bleBondCount() { return 0; }
void bleBonds(Print&) {}
void bleDisconnect(uint16_t, bool) {}
void bleAcceptAll() {}
void blePairing(bool) {}
void bleDisconnectAll() {}
void bleSetOn(bool on) { radio = on; }
bool bleOn() { return radio; }
int bleAway() { return 0; }
String bleAwayName(int) { return String(); }
void bleAllow(int) {}
bool bleFull() { return false; }
void bleRename(uint16_t, const String&) {}
void bleText(const String&) {}
void bleHello(uint16_t, const String&, const String&) {}
void bleActivity(uint16_t, uint32_t) {}
void bleMedia(uint16_t) {}
void bleAction(const char*) {}
void bleMode(bool) {}
void bleSeek(float) {}
uint32_t blePasskey() { return 0; }
const char* bleName() { return "Owly EMU"; }
int bleRssi(uint16_t) { return -50; }
void bleCard(const uint8_t*, bool) {}
bool bleHeard(uint8_t*, int&) { return false; }

// ---- Wi-Fi: off
void netBegin(const NetPage&) {}
void netUsed() {}
void netPoll() {}
void netTimezone(long) {}
void netSetZone(long) {}
bool netZoneKnown() { return true; }
void netAskTime() {}
long netZone() { return 0; }
void netStation() {}
void netJoin(const String&) {}
void netAuto() {}
bool netKnown(const String&) { return false; }
void netForget(const String&) {}
int netKnownCount() { return 0; }
String netKnownName(int) { return String(); }
String netFailed() { return String(); }
void netHotspot() {}
void netOff() {}
NetMode netMode() { return NetMode::Off; }
bool netOnline() { return false; }
String netName() { return String(); }
String netKey() { return String(); }
String netAddress() { return String(); }
String netWebName() { return "owly-emu.local"; }
String netPin() { return "000000"; }
const char* netProblem() { return "No Wi-Fi in the emulator"; }
void netDoneLooking() {}
String netSaved() { return String(); }
void netSave(const String&, const String&) {}
void netScan(bool) {}
int netScanCount() { return 0; }
String netScanName(int) { return String(); }
bool netScanLocked(int) { return false; }

const NetPage WEB_PAGE = {};

// ---- Play mode: the screens work, with nothing on the other end to steer
static PlayState state;
static bool playing = false;
static PlayObject object = PlayObject::Wheel;
bool playModeActive() { return playing; }
void playModeBoot() {}
void playModeSwitch(bool on) { playing = on; }
void playPoll() {}
void playNextDevice() {}
bool playConnected() { return false; }
const PlayState& playState() { return state; }
PlayObject playObject() { return object; }
PlayOutput playOutput() { return playOutputFor(object, false); }
String playGame() { return String(); }
void playSetGame(const String&) {}
void playSetObject(PlayObject o) { object = o; }
void playRecentre() {}
void playTouch(bool) {}
void playMouse(bool left, bool right, int, int, int) { state.b = left, state.a = right; }
void playClick() {}
void playPull(bool down) { state.power = down ? 0.5f : 0; }
const char* playObjectName(PlayObject o) {
  static const char* const NAMES[] = {"Wheel", "Board", "Paddle", "Cue", "Runner", "Plane", "Mouse"};
  return NAMES[(int)o];
}

// ---- LVGL's memory: the computer's own
extern "C" {
void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
void* lv_malloc_core(size_t n) { return malloc(n); }
void* lv_realloc_core(void* p, size_t n) { return realloc(p, n); }
void lv_free_core(void* p) { free(p); }
void lv_mem_monitor_core(lv_mem_monitor_t*) {}
lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
}
