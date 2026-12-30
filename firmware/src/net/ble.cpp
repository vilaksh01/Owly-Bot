// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// One Bluetooth LE peripheral that serves several links at once:
//  - iPhone: we read its notifications (ANCS) and clock (CTS) over the incoming link.
//  - Computers: they write JSON lines to a Nordic UART service. Encryption with a passkey
//    is required, because approvals travel this way.
//  - Anything: it is also a media remote (HID consumer control).
//
// Three tasks are involved. NimBLE's own task only queues events. loop() owns all state.
// Calls that wait for the other end (discovery, reads, writes) run in the worker task,
// so a slow phone can never freeze the screen.
#include "net/ble.h"
#include "core/settings.h"
#include "hal/board.h"
#include "core/media.h"

#include <ArduinoJson.h>
#include <M5Unified.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>

#include <map>
#include <vector>

#include "hal/fx.h"
#include "hal/power.h"
#include "core/state.h"
#include "core/theme.h"
#include "core/store.h"

#define NUS_SERVICE "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_TX "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

#define AMS_SERVICE "89D3502B-0F36-433A-8EF4-C502AD55F8DC"
#define AMS_UPDATE "2F7CABCE-808D-411F-9A0C-BB92BA96C102"
#define AMS_REMOTE "9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2"
#define ANCS_SERVICE "7905F431-B5CE-4E99-A40F-4B1E122D00D0"
#define ANCS_SOURCE "9FBF120D-6301-42D9-8C58-25E699A21DBD"
#define ANCS_CONTROL "69D1D8F3-45E1-49A8-9821-9BBDFDAAD9D9"
#define ANCS_DATA "22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB"

static const char* const DEVICE_NAME = "Owly";
static const uint16_t NO_CONN = 0xFFFF;

// ---------------------------------------------------------------- events for loop()
static volatile bool radioOn = true;
static BleEvents tell;

enum class Ev : uint8_t { Rx, Secured, Gone, AncsSource, AncsData, MediaOn, Probed, NowPlayingInfo, PhoneTime, Commands };
struct Event {
  Ev type;
  uint16_t conn;
  uint16_t len;
  uint8_t data[244];
};
static QueueHandle_t events;

static void post(Ev type, uint16_t conn, const uint8_t* data = nullptr, size_t len = 0) {
  do {  // long writes are split so nothing is truncated
    Event e;
    e.type = type;
    e.conn = conn;
    e.len = min(len, sizeof(e.data));
    if (e.len) memcpy(e.data, data, e.len);
    xQueueSend(events, &e, pdMS_TO_TICKS(50));
    data += e.len;
    len -= e.len;
  } while (len);
}

// ---------------------------------------------------------------- jobs for the worker
enum class Do : uint8_t { Probe, Write, Remote, Drop };
struct Job {
  Do what;
  uint16_t conn;
  uint8_t len;
  uint8_t data[64];
};
static QueueHandle_t jobs;

// Probe results: data[0], then the clock (phone) or the device name (others).
enum : uint8_t { NOT_A_PHONE, IS_PHONE, PHONE_NOT_ALLOWED };

static NimBLEServer* server;
static NimBLECharacteristic* tx;
static volatile uint32_t passkey = 0;
static volatile uint16_t ancsConn = NO_CONN;                // used by the notify callbacks
static NimBLERemoteCharacteristic* control = nullptr;       // worker task only
static NimBLERemoteCharacteristic* amsRemote = nullptr;     // the phone's player, to be told what to do

static void queue(Do what, uint16_t conn = NO_CONN, const uint8_t* data = nullptr, size_t len = 0) {
  Job j = {what, conn, (uint8_t)min(len, sizeof(j.data)), {}};
  if (j.len) memcpy(j.data, data, j.len);
  xQueueSend(jobs, &j, 0);
}

static void probe(uint16_t conn) {
  uint8_t result[32] = {NOT_A_PHONE};
  size_t length = 1;
  if (control) {  // the phone is already connected; do not disturb its client
    post(Ev::Probed, conn, result, length);
    return;
  }
  NimBLEClient* client = server->getClient(conn);
  if (!client) {
    post(Ev::Probed, conn, result, length);
    return;
  }
  NimBLERemoteService* ancs = client->getService(ANCS_SERVICE);
  if (!ancs) {  // not an iPhone: ask what it is called
    NimBLERemoteService* gap = client->getService(NimBLEUUID((uint16_t)0x1800));
    NimBLERemoteCharacteristic* name = gap ? gap->getCharacteristic(NimBLEUUID((uint16_t)0x2A00)) : nullptr;
    if (name) {
      NimBLEAttValue v = name->readValue();
      size_t n = min<size_t>(v.size(), sizeof(result) - 1);
      memcpy(result + 1, v.data(), n);
      length = n + 1;
    }
    server->deleteClient();
    post(Ev::Probed, conn, result, length);
    return;
  }
  NimBLERemoteCharacteristic* source = ancs->getCharacteristic(ANCS_SOURCE);
  NimBLERemoteCharacteristic* data = ancs->getCharacteristic(ANCS_DATA);
  NimBLERemoteCharacteristic* points = ancs->getCharacteristic(ANCS_CONTROL);
  ancsConn = conn;
  bool ok = source && data && points &&
            data->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* p, size_t n, bool) {
              post(Ev::AncsData, ancsConn, p, n);
            }) &&
            source->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* p, size_t n, bool) {
              post(Ev::AncsSource, ancsConn, p, n);
            });
  if (!ok) {  // waiting for "Share System Notifications"
    ancsConn = NO_CONN;
    server->deleteClient();
    result[0] = PHONE_NOT_ALLOWED;
    post(Ev::Probed, conn, result, length);
    return;
  }
  control = points;
  result[0] = IS_PHONE;
  NimBLERemoteService* ams = client->getService(AMS_SERVICE);  // what is playing on the phone
  NimBLERemoteCharacteristic* update = ams ? ams->getCharacteristic(AMS_UPDATE) : nullptr;
  if (update && update->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* p, size_t n, bool) {
        post(Ev::NowPlayingInfo, ancsConn, p, n);
      })) {
    const uint8_t player[] = {0, 0, 1};        // player: name, playback state
    const uint8_t track[] = {2, 0, 2, 3};      // track: artist, title, duration
    const uint8_t queue[] = {1, 2, 3};         // queue: shuffle, repeat
    update->writeValue(player, sizeof(player), true);
    update->writeValue(track, sizeof(track), true);
    update->writeValue(queue, sizeof(queue), true);
    amsRemote = ams->getCharacteristic(AMS_REMOTE);
    if (amsRemote && amsRemote->canNotify()) {  // which buttons the player on the phone will answer
      const uint8_t none = 0;
      post(Ev::Commands, ancsConn, &none, 0);  // nothing is promised until the phone lists it
      amsRemote->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* p, size_t n, bool) {
        post(Ev::Commands, ancsConn, p, n);
      });
    }
  }
  NimBLERemoteService* time = client->getService(NimBLEUUID((uint16_t)0x1805));
  NimBLERemoteCharacteristic* now = time ? time->getCharacteristic(NimBLEUUID((uint16_t)0x2A2B)) : nullptr;
  if (now) {
    if (now->canNotify())  // the phone says when its clock changes: travel, daylight saving
      now->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* p, size_t n, bool) {
        post(Ev::PhoneTime, ancsConn, p, n);
      });
    NimBLEAttValue v = now->readValue();
    if (v.size() >= 7) {
      memcpy(result + 1, v.data(), 7);
      length = 8;
    }
  }
  post(Ev::Probed, conn, result, length);
}

static void worker(void*) {
  Job j;
  for (;;) {
    if (xQueueReceive(jobs, &j, portMAX_DELAY) != pdTRUE) continue;
    if (j.what == Do::Probe) {
      probe(j.conn);
    } else if (j.what == Do::Write) {
      if (control) control->writeValue(j.data, j.len, true);
    } else if (j.what == Do::Remote) {
      if (amsRemote) amsRemote->writeValue(j.data, j.len, true);
    } else {
      control = nullptr;
      amsRemote = nullptr;
      ancsConn = NO_CONN;
      server->deleteClient();
    }
  }
}

// ---------------------------------------------------------------- links
struct Link {
  uint16_t conn = NO_CONN;
  String rx, name, os;
  NimBLEAddress address;  // identity, stable across reconnects
  bool bridge = false, media = false, probing = false;
  uint8_t tries = 0, limit = 3;  // looking for the iPhone's message service
  uint32_t probeAt = 0;
  uint32_t activeMs = 0;  // when its keyboard or mouse was last used, as its bridge says
};
static Link links[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
struct Away {
  NimBLEAddress address;
  String name;
};
static std::vector<Away> blocked;  // disconnected by you; forgotten on restart
static uint16_t phoneConn = NO_CONN;
static uint32_t phoneSince = 0;  // when this link to the iPhone was made

static NimBLEHIDDevice* hid;
static NimBLECharacteristic *mediaKeys, *mouseReport, *padInput;
static volatile bool playing = false;  // read by NimBLE's task too

// A remote (play, skip, volume), a mouse and a game pad. No keyboard, so phones keep their on-screen
// keyboard and computers do not ask to set one up.
static uint8_t REPORT_MAP[] = {0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x26,
                               0xFF, 0x03, 0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01,
                               0x81, 0x00, 0xC0,
    // 2: mouse, three buttons, movement and a wheel
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01, 0x05, 0x01,
    0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0,
    // 3: game pad, 16 buttons and two sticks
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x03, 0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x10, 0x81, 0x02, 0x05, 0x01, 0x15, 0x81, 0x25, 0x7F, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32,
    0x09, 0x35, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, 0xC0};

static bool isBlocked(const NimBLEAddress& a) {
  for (auto& b : blocked)
    if (b.address == a) return true;
  return false;
}

static void unblock(const NimBLEAddress& a) {
  for (size_t i = blocked.size(); i-- > 0;)
    if (blocked[i].address == a) blocked.erase(blocked.begin() + i);
}

// A device you disconnected is trying to come back. Without a word it just looks broken.
static void turnedAway(const NimBLEAddress& a) {
  static uint32_t told = 0;
  if (told && millis() - told < 60000) return;  // it retries every few seconds
  told = millis() | 1;
  for (auto& b : blocked)
    if (b.address == a) toast("Bluetooth", b.name + " wants to reconnect. Tap to allow it.", SIGNAL);
  alert(Alert::Soft);
}

static Link* linkFor(uint16_t conn, bool create) {
  for (auto& l : links)
    if (l.conn == conn) return &l;
  if (create)
    for (auto& l : links)
      if (l.conn == NO_CONN) {
        l = Link();
        l.conn = conn;
        l.probeAt = millis() + 800;  // iOS offers its services a moment after pairing
        return &l;
      }
  return nullptr;
}

// Rebuild the device list the screens use.
static void listDevices() {
  int computers = 0, n = 0;
  bool targetAlive = false;
  for (auto& d : st.devices) d = Device();
  for (auto& l : links) {
    if (l.conn == NO_CONN) continue;
    bool phone = l.conn == phoneConn;
    if (!phone) computers++;
    Device& d = st.devices[n];
    d.used = true;
    d.conn = l.conn;
    d.phone = phone;
    d.bridge = l.bridge;
    d.media = l.media;
    d.os = l.os;
    d.id = l.address.toString().c_str();
    d.name = storeDeviceName(d.id);
    if (!d.name.length()) d.name = phone ? String("iPhone") : l.name.length() ? l.name : "Device " + String(n + 1);
    targetAlive |= l.conn == st.target;
    n++;
  }
  if (!targetAlive) st.target = n ? st.devices[0].conn : NO_CONN;
  for (auto& a : st.decks) {  // a computer that left takes its keys with it: its number is reused
    bool here = false;
    for (int i = 0; i < n; i++) here |= st.devices[i].conn == a.conn;
    if (!here) a.count = 0;
  }
  st.computers = computers;
  st.phone = phoneConn != NO_CONN;
  st.dirty = true;
}

// ---------------------------------------------------------------- NimBLE callbacks
class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    Serial.printf("ble: connected %s\n", info.getAddress().toString().c_str());
    NimBLEDevice::startSecurity(info.getConnHandle());
    if (radioOn) NimBLEDevice::startAdvertising();  // stay visible for the next device
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
    Serial.printf("ble: disconnected %s reason 0x%x\n", info.getAddress().toString().c_str(), reason);
    askedToWake &= ~(1u << (info.getConnHandle() & 31));
    passkey = 0;
    post(Ev::Gone, info.getConnHandle());
    if (radioOn) NimBLEDevice::startAdvertising();
  }
  // Computers and phones let a device with media keys sleep through many radio slots ("latency"),
  // which saves it little here and makes everything sent to it wait about a third of a second a
  // packet. Ask once per connection to be listened to every time.
  uint32_t askedToWake = 0;  // one bit per connection handle
  void onConnParamsUpdate(NimBLEConnInfo& info) override {
    Serial.printf("ble: link interval=%d latency=%d\n", info.getConnInterval(), info.getConnLatency());
    uint32_t bit = 1u << (info.getConnHandle() & 31);
    if (info.getConnLatency() > 4 && !(askedToWake & bit)) {
      askedToWake |= bit;
      server->updateConnParams(info.getConnHandle(), playing ? 9 : 12, playing ? 12 : 24, 0, 500);  // ms x 1.25; 5 s
    }
  }
  uint32_t onPassKeyDisplay() override {
    passkey = 100000 + esp_random() % 900000;
    return passkey;
  }
  void onAuthenticationComplete(NimBLEConnInfo& info) override {
    uint8_t codeTyped = passkey != 0;  // a new pairing, approved by reading the code off Owly
    passkey = 0;
    Serial.printf("ble: pairing %s encrypted=%d bonded=%d new=%d\n", info.getAddress().toString().c_str(),
                  info.isEncrypted(), info.isBonded(), codeTyped);
    if (info.isEncrypted()) {
      // Long radio packets. Without asking, each write of a computer's is sent in ten pieces,
      // one per connection event, and a screenful of agent news takes seconds to arrive.
      server->setDataLen(info.getConnHandle(), 251);
      post(Ev::Secured, info.getConnHandle(), &codeTyped, 1);
    } else {
      // Try again on a fresh connection, and keep the pairing: a link lost halfway through
      // ends here too, and a pairing deleted then would leave the phone locked out until you
      // made it forget Owly. A phone that really has forgotten pairs again over the old one.
      server->disconnect(info.getConnHandle());
    }
  }
};

class RxCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
    NimBLEAttValue v = c->getValue();
    post(Ev::Rx, info.getConnHandle(), v.data(), v.size());
  }
};

class MediaCb : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
    if (value) post(Ev::MediaOn, info.getConnHandle());
  }
};

// ---------------------------------------------------------------- the inbox
static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

static void removeNote(uint32_t uid) {
  for (int i = 0; i < st.noteCount; i++) {
    if (st.notes[i].uid != uid) continue;
    for (int j = i; j < st.noteCount - 1; j++) st.notes[j] = st.notes[j + 1];
    st.noteCount--;
    if (st.unread > st.noteCount) st.unread = st.noteCount;
    st.dirty = true;
    return;
  }
}

static uint32_t appColor(const String& id) {
  if (id.indexOf("teams") >= 0) return 0x7B6CFF;
  if (id.indexOf("WhatsApp") >= 0 || id == "com.apple.MobileSMS") return 0x25D366;
  if (id.indexOf("Outlook") >= 0 || id.indexOf("mail") >= 0) return 0x1E90FF;
  if (id.indexOf("anthropic") >= 0) return 0xFF7A40;
  if (id.indexOf("openai") >= 0) return 0x10A37F;
  if (id.indexOf("perplexity") >= 0) return 0x20B8CD;
  if (id.indexOf("gemini") >= 0 || id.indexOf("copilot") >= 0) return 0x8E6CFF;
  if (id == "com.apple.mobilephone") return 0xFF3040;
  return 0x3090FF;
}

static std::map<String, String> learned;  // bundle id -> the name the iPhone shows

static String appName(const String& id) {
  static const char* const known[][2] = {
      {"com.microsoft.skype.teams", "Teams"},   {"com.microsoft.Office.Outlook", "Outlook"},
      {"net.whatsapp.WhatsApp", "WhatsApp"},    {"net.whatsapp.WhatsAppSMB", "WhatsApp"},    {"com.apple.MobileSMS", "Messages"},
      {"com.apple.mobilephone", "Phone"},       {"com.apple.mobilemail", "Mail"},
      {"com.apple.mobilecal", "Calendar"},      {"com.openai.chat", "ChatGPT"},
      {"com.anthropic.claude", "Claude"},       {"com.google.Gmail", "Gmail"},
      {"ph.telegra.Telegraph", "Telegram"},     {"com.tinyspeck.chatlyio", "Slack"},
      {"ai.perplexity.app", "Perplexity"},      {"com.google.gemini", "Gemini"},
      {"com.microsoft.copilot", "Copilot"},
  };
  for (auto& k : known)
    if (id == k[0]) return k[1];
  auto it = learned.find(id);
  if (it != learned.end()) return it->second;
  return id.substring(id.lastIndexOf('.') + 1);
}

void addMessage(uint32_t uid, const String& app, const String& title, const String& body,
                uint32_t color, const String& at) {
  removeNote(uid);
  for (int i = min(st.noteCount, MAX_NOTES - 1); i > 0; i--) st.notes[i] = st.notes[i - 1];
  Note& n = st.notes[0];
  n.clearsOnPhone = false;  // the slot still holds the message that was here before
  n.fromPhone = uid < LOCAL_IDS;
  n.source = "";
  n.uid = uid;
  n.app = plain(app, 12);
  n.title = plain(title, 40);
  n.body = plain(body, 160);
  n.color = color;
  n.at = at.length() ? at : timeNow();
  if (st.noteCount < MAX_NOTES) st.noteCount++;
  st.dirty = true;
}

void addEvent(const String& who, const String& title, const String& body, uint32_t color) {
  static uint32_t next = LOCAL_IDS;
  addMessage(next++, who, title, body, color);
}

// ---------------------------------------------------------------- what is playing (AMS)
static void onNowPlaying(uint16_t conn, const uint8_t* p, size_t len) {
  if (len < 3 || conn == NO_CONN) return;
  NowPlaying& n = npPhone;
  bool was = n.playing;
  uint8_t entity = p[0], attribute = p[1];
  String value;
  value.concat((const char*)p + 3, len - 3);
  if (entity == 0 && attribute == 0) {
    n.app = plain(value, 16);
  } else if (entity == 0 && attribute == 1) {  // "state,rate,elapsed"
    int a = value.indexOf(','), b = value.indexOf(',', a + 1);
    n.playing = value.toInt() == 1;
    n.rate = a > 0 ? value.substring(a + 1).toFloat() : 1;
    n.elapsed = b > 0 ? value.substring(b + 1).toFloat() : 0;
    n.atMs = millis();
  } else if (entity == 2 && attribute == 0) {
    n.artist = value.length() ? plain(value, 40) : String();
  } else if (entity == 2 && attribute == 2) {
    n.title = value.length() ? plain(value, 64) : String();
  } else if (entity == 2 && attribute == 3) {
    n.duration = value.toFloat();
  } else if (entity == 1 && attribute == 2) {  // shuffle: off, one, all
    n.shuffle = value.toInt() != 0;
    n.modes = true;
  } else if (entity == 1 && attribute == 3) {  // repeat: off, one, all
    n.repeat = constrain((int)value.toInt(), 0, 2);
    n.modes = true;
  } else {
    return;
  }
  n.conn = conn;
  n.changedMs = millis();
  mediaPublish(n, n.playing && !was);
}

// AMS lists the commands the player will take: 7 and 8 are the next repeat and shuffle setting.
static void onCommands(uint16_t conn, const uint8_t* p, size_t len) {
  if (conn == NO_CONN) return;
  NowPlaying& n = npPhone;
  n.canRepeat = n.canShuffle = false;
  for (size_t i = 0; i < len; i++) n.canRepeat |= p[i] == 7, n.canShuffle |= p[i] == 8;
  n.conn = conn;
  n.changedMs = millis();
  mediaPublish(n, false);
}

// ---------------------------------------------------------------- ANCS
struct Pending {
  uint32_t uid;
  bool preexisting;
  uint8_t category;  // ANCS: 1 incoming call, 2 missed call, 4 social, 6 email...
  uint8_t flags;     // ANCS: 8 = has an accept action, 16 = has a decline / end action
};
static Pending pending[24];
static int pendingCount = 0;
static bool fetching = false;
static Pending current;
static uint32_t fetchStartMs = 0;
static uint8_t dataBuf[900];
static size_t dataLen = 0;

// The phone sends the date as "yyyyMMddTHHmmss", in its own local time.
static long secondsAgo(const String& date) {
  struct tm t = {};
  if (sscanf(date.c_str(), "%4d%2d%2dT%2d%2d%2d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min,
             &t.tm_sec) != 6)
    return 0;
  t.tm_year -= 1900, t.tm_mon -= 1, t.tm_isdst = -1;
  return (long)(time(nullptr) - mktime(&t));
}

static void addNote(const String& appId, const String& title, const String& body, const String& date,
                    bool preexisting) {
  uint32_t color = appColor(appId);
  addMessage(current.uid, appName(appId), title, body, color,
             date.length() >= 13 ? date.substring(9, 11) + ":" + date.substring(11, 13) : String(""));
  // On a call, the iPhone's "dismiss" action means hang up. Only the kinds that are plainly
  // messages are ever acted on; calls (1), "other" (0) and newer kinds stay untouched.
  st.notes[0].clearsOnPhone = current.category >= 2 && current.category <= 11;
  Serial.printf("note: category %u from %s\n", current.category, appId.c_str());
  if (current.category == 1 || current.category == 12) {  // ringing, or in progress
    st.call.uid = current.uid;
    st.call.ringing = current.category == 1;
    st.call.active = current.category == 12;
    st.call.canAccept = st.call.ringing && (current.flags & 0x08);
    st.call.canEnd = current.flags & 0x10;
    st.call.who = plain(title, 28);
    st.call.app = appName(appId);
    st.dirty = true;
    storeMessage(st.call.app, title, body);
    return;  // the call screen takes it from here
  }
  // iOS can present an old message as new just after it connects. What was sent minutes before
  // we were listening is not news either.
  if (millis() - phoneSince < 30000 && st.clockFresh && !cfg.manualTime && secondsAgo(date) > 120) preexisting = true;
  if (preexisting) return;  // already on the phone before we connected: no buzz
  if (st.unread < st.noteCount) st.unread++;
  storeMessage(st.notes[0].app, title, body);
  tell.message();
  if (storeQuietApp(appId)) return;
  bool vip = storeImportant(title + " " + body);
  toast(st.notes[0].app + ": " + st.notes[0].title, st.notes[0].body, color);
  st.toast.uid = st.notes[0].uid;
  alert(vip ? Alert::Strong : Alert::Normal, color);
}

// Ask the phone what it calls an app we do not know.
static String wanted;  // bundle id being asked about, or ""
static uint32_t wantedMs = 0;

static void askAppName(const String& id) {
  if (phoneConn == NO_CONN || wanted.length() || learned.count(id) || appName(id) != id.substring(id.lastIndexOf('.') + 1))
    return;
  if (id.length() + 3 > sizeof(Job::data)) return;
  std::vector<uint8_t> ask;
  ask.push_back(1);  // get app attributes
  for (size_t i = 0; i <= id.length(); i++) ask.push_back(id.c_str()[i]);
  ask.push_back(0);  // display name
  wanted = id;
  wantedMs = millis();
  dataLen = 0;
  queue(Do::Write, phoneConn, ask.data(), ask.size());
}

// Reply: 1, the bundle id, 0, attribute 0, length, name.
static void onAppName() {
  size_t at = 1 + wanted.length() + 1;
  if (dataLen < at + 3) return;
  size_t n = dataBuf[at + 1] | (dataBuf[at + 2] << 8);
  if (dataLen < at + 3 + n) return;
  String name;
  name.concat((const char*)dataBuf + at + 3, n);
  String shown = plain(name, 12), shortId = wanted.substring(wanted.lastIndexOf('.') + 1);
  if (shown.length()) {
    learned[wanted] = shown;
    String before = plain(shortId, 12);
    for (int i = 0; i < st.noteCount; i++)
      if (st.notes[i].app == before) st.notes[i].app = shown;
    st.dirty = true;
  }
  wanted = "";
}

static void onSourceEvent(const uint8_t* p, size_t len) {
  if (len < 8) return;
  uint32_t uid = rd32(p + 4);
  if (p[0] == 2) {  // removed on the phone
    if (uid == st.call.uid) st.call = Call(), st.dirty = true;
    removeNote(uid);
    return;
  }
  if (pendingCount == (int)(sizeof(pending) / sizeof(*pending))) {
    memmove(pending, pending + 1, sizeof(pending) - sizeof(*pending));  // drop the oldest
    pendingCount--;
  }
  pending[pendingCount++] = {uid, (p[1] & 0x04) != 0, p[2], p[1]};
}

static void fetchNext() {
  if (fetching && millis() - fetchStartMs > 3000) fetching = false;
  if (wanted.length() && millis() - wantedMs > 3000) wanted = "";
  if (fetching || wanted.length() || !pendingCount || phoneConn == NO_CONN) return;
  current = pending[0];
  memmove(pending, pending + 1, --pendingCount * sizeof(*pending));
  uint8_t cmd[] = {0,  // get notification attributes
                   (uint8_t)current.uid, (uint8_t)(current.uid >> 8),
                   (uint8_t)(current.uid >> 16), (uint8_t)(current.uid >> 24),
                   0,               // app id
                   1, 128, 0,       // title, max 128 bytes
                   3, 144, 1,       // message, max 400 bytes
                   5};              // date
  dataLen = 0;
  fetching = true;
  fetchStartMs = millis();
  queue(Do::Write, phoneConn, cmd, sizeof(cmd));
}

// The reply may arrive in several pieces: parse again until all 4 attributes are complete.
static void onDataEvent(const uint8_t* p, size_t len) {
  if (!fetching && !wanted.length()) return;
  if (dataLen + len > sizeof(dataBuf)) len = sizeof(dataBuf) - dataLen;
  memcpy(dataBuf + dataLen, p, len);
  dataLen += len;
  if (wanted.length()) {
    if (dataLen && dataBuf[0] == 1) onAppName();
    return;
  }
  if (dataLen < 5 || dataBuf[0] != 0 || rd32(dataBuf + 1) != current.uid) return;
  String attr[6];
  size_t i = 5;
  for (int k = 0; k < 4; k++) {
    if (i + 3 > dataLen) return;
    uint8_t id = dataBuf[i];
    size_t n = dataBuf[i + 1] | (dataBuf[i + 2] << 8);
    i += 3;
    if (i + n > dataLen) return;
    if (id < 6) attr[id].concat((const char*)dataBuf + i, n);
    i += n;
  }
  fetching = false;
  addNote(attr[0], attr[1], attr[3], attr[5], current.preexisting);
  askAppName(attr[0]);
}

// The only place a call is ever touched: the buttons on the call screen.
void bleCall(bool accept) {
  if (phoneConn == NO_CONN || !(accept ? st.call.canAccept : st.call.canEnd)) return;
  uint32_t uid = st.call.uid;
  uint8_t cmd[] = {2, (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24),
                   (uint8_t)(accept ? 0 : 1)};
  queue(Do::Write, phoneConn, cmd, sizeof(cmd));
}

void bleDismiss(uint32_t uid) {
  bool onPhone = false;
  for (int i = 0; i < st.noteCount; i++)
    if (st.notes[i].uid == uid) onPhone = st.notes[i].clearsOnPhone;
  if (onPhone && phoneConn != NO_CONN && uid < LOCAL_IDS) {
    uint8_t cmd[] = {2, (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24),
                     1};  // negative action = clear
    queue(Do::Write, phoneConn, cmd, sizeof(cmd));
  }
  removeNote(uid);
}

// ---------------------------------------------------------------- looking for the phone
static void findPhone() {
  if (phoneConn != NO_CONN) return;
  for (auto& l : links)
    if (l.probing) return;  // one at a time
  for (auto& l : links) {
    if (l.conn == NO_CONN || l.bridge || (int32_t)(millis() - l.probeAt) < 0) continue;
    if (l.tries < 250) l.tries++;
    l.probing = true;
    queue(Do::Probe, l.conn);
    return;
  }
}

static void onProbed(uint16_t conn, const uint8_t* data, size_t len) {
  Link* l = linkFor(conn, false);
  if (!l || !len) return;
  l->probing = false;
  l->probeAt = millis() + (l->tries < l->limit ? 4000 : 60000);  // quick at first, then once a minute
  if (data[0] == IS_PHONE) {
    if (phoneConn != conn) phoneSince = millis();
    phoneConn = conn;
    if (len >= 8) {
      if (!cfg.manualTime) setClock(data[1] | (data[2] << 8), data[3], data[4], data[5], data[6], data[7]);
      st.clockFresh = true;
    }
    listDevices();
    if (np.conn == conn && np.playing) mediaStarted();  // its track arrived before this did
    fxConnect(true);
  } else if (data[0] == PHONE_NOT_ALLOWED) {
    l->limit = 20;  // give you time to allow notifications on the phone
  } else if (len > 1 && !l->name.length()) {
    String name;
    name.concat((const char*)data + 1, len - 1);
    l->name = deviceName(name);
    listDevices();
  }
}

// ---------------------------------------------------------------- setup
static void startServices() {
  server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCb());
  NimBLEService* uart = server->createService(NUS_SERVICE);
  NimBLECharacteristic* rx = uart->createCharacteristic(
      NUS_RX, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE_ENC |
                  NIMBLE_PROPERTY::WRITE_AUTHEN);
  rx->setCallbacks(new RxCb());
  tx = uart->createCharacteristic(
      NUS_TX, NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC |
                  NIMBLE_PROPERTY::READ_AUTHEN);

  hid = new NimBLEHIDDevice(server);
  hid->setManufacturer("Owly");
  hid->setPnp(0x02, 0x303A, 0x4001, 0x0100);
  hid->setHidInfo(0x00, 0x01);
  hid->setReportMap(REPORT_MAP, sizeof(REPORT_MAP));
  mediaKeys = hid->getInputReport(1);
  mediaKeys->setCallbacks(new MediaCb());
  mouseReport = hid->getInputReport(2);
  padInput = hid->getInputReport(3);
}

static NimBLEAdvertisementData usualAdvert, swiftAdvert;

static void startAdvertising() {
  // Advert: flags + UART service (the bridge filters on it) + remote-control identity, which
  // is what makes it show up in the Bluetooth settings of iOS, macOS, Windows and Linux.
  // Scan response: "please show me ANCS" (for the iPhone) + name. Both fit in 31 bytes.
  NimBLEAdvertisementData rsp, &adv = usualAdvert;
  adv = NimBLEAdvertisementData();
  adv.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  adv.addServiceUUID(NUS_SERVICE);
  adv.addServiceUUID(NimBLEUUID((uint16_t)0x1812));
  adv.setAppearance(0x0180);  // generic remote control
  uint8_t solicit[18] = {17, 0x15};  // 128-bit service solicitation, little endian
  NimBLEUUID ancs(ANCS_SERVICE);
  memcpy(solicit + 2, ancs.getValue(), 16);
  rsp.addData(solicit, sizeof(solicit));
  rsp.setName(bleName());
  // Windows "Swift Pair": Microsoft, beacon 3, pair over LE, reserved byte. The name comes from the
  // scan response. It does not fit beside the bridge's service, so it is only sent while pairing.
  swiftAdvert = NimBLEAdvertisementData();
  swiftAdvert.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  swiftAdvert.addServiceUUID(NimBLEUUID((uint16_t)0x1812));
  swiftAdvert.setAppearance(0x0180);
  swiftAdvert.setManufacturerData(std::vector<uint8_t>{0x06, 0x00, 0x03, 0x00, 0x80});
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  a->enableScanResponse(true);
  a->setMinInterval(244);  // 152 to 211 ms: still found quickly, far less radio time
  a->setMaxInterval(338);
  a->setAdvertisementData(adv);
  a->setScanResponseData(rsp);
  a->start();
}

// Each connection ends the advertisement, and starting it again from the callback can fail. Without this
// Owly then stays out of sight: a bridge that lost its link would never find it.
static void stayVisible(uint32_t now) {
  static uint32_t lookedAt = 0;
  if (now - lookedAt < 1000) return;
  lookedAt = now;
  if (!radioOn || bleFull() || NimBLEDevice::getAdvertising()->isAdvertising()) return;
  Serial.printf("ble: visible again=%d\n", NimBLEDevice::startAdvertising());
}

// ---------------------------------------------------------------- other Owlys
// The advertisement phones look for has no room to spare, so the card takes its place for
// SHOW_MS in every SHOW_EVERY. Listening lasts longer than that gap, so two Owlys always
// hear each other.
static const uint32_t SHOW_MS = 400, SHOW_EVERY = 2000, LISTEN_MS = 2500, LISTEN_EVERY = 15000;
struct Heard {
  uint8_t card[16];
  int8_t rssi;
};
static QueueHandle_t heard = nullptr;
static uint8_t myCard[16];
static bool carded = false, showing = false, keen = false;

class ScanCb : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* d) override {
    for (uint8_t i = 0; i < d->getServiceUUIDCount(); i++) {
      NimBLEUUID uuid = d->getServiceUUID(i);
      if (uuid.bitSize() != 128) continue;
      Heard h;
      const uint8_t* air = uuid.getValue();  // little end first
      for (int k = 0; k < 16; k++) h.card[k] = air[15 - k];
      if (memcmp(h.card, "OWL", 3) != 0) continue;
      h.rssi = d->getRSSI();
      xQueueSend(heard, &h, 0);
      return;
    }
  }
};

void bleCard(const uint8_t* card, bool eager) {
  carded = card != nullptr;
  keen = eager;
  if (card) memcpy(myCard, card, sizeof(myCard));
}

bool bleHeard(uint8_t card[16], int& rssi) {
  Heard h;
  if (!heard || xQueueReceive(heard, &h, 0) != pdTRUE) return false;
  memcpy(card, h.card, 16);
  rssi = h.rssi;
  return true;
}

// While "Pair a device" is open, the advertisement alternates with the one Windows answers with
// an offer to pair. The bridge's service is in the other, so it is still found.
static bool pairing = false, swiftShown = false;

static void pollPairing(uint32_t now) {
  static uint32_t swappedAt = 0;
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  bool want = pairing && radioOn && !passkey && !bleFull();
  if (want && now - swappedAt >= 700) {
    swappedAt = now;
    swiftShown = !swiftShown;
    a->setAdvertisementData(swiftShown ? swiftAdvert : usualAdvert);
  } else if (!want && swiftShown) {
    swiftShown = false;
    a->setAdvertisementData(usualAdvert);
  }
}

void blePairing(bool on) { pairing = on; }

static void pollCards() {
  static uint32_t shownAt = 0, listenedAt = 0;
  uint32_t now = millis();
  bool on = carded && radioOn && !pairing;
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  if (showing && (!on || now - shownAt >= SHOW_MS)) {
    showing = false;
    a->setAdvertisementData(usualAdvert);
  } else if (on && !showing && now - shownAt >= SHOW_EVERY) {
    shownAt = now;
    uint8_t air[16];
    for (int k = 0; k < 16; k++) air[k] = myCard[15 - k];
    NimBLEAdvertisementData card;
    card.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
    card.addServiceUUID(NimBLEUUID(air, sizeof(air)));
    showing = a->setAdvertisementData(card);
  }
  if (on && !passkey && (!listenedAt || now - listenedAt >= (keen ? LISTEN_MS + 100 : LISTEN_EVERY))) {  // never while pairing
    listenedAt = now | 1;
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (!heard) {
      heard = xQueueCreate(8, sizeof(Heard));
      static ScanCb callbacks;
      scan->setScanCallbacks(&callbacks, true);
      scan->setActiveScan(false);  // only listen
      scan->setInterval(60);
      scan->setWindow(30);
      scan->setMaxResults(0);
    }
    scan->start(LISTEN_MS, false, true);
  }
}

void bleBegin(const BleEvents& to) {
  tell = to;
  events = xQueueCreate(48, sizeof(Event));
  jobs = xQueueCreate(48, sizeof(Job));
  NimBLEDevice::init(bleName());
  NimBLEDevice::setMTU(247);
  NimBLEDevice::setSecurityAuth(true, true, true);  // bond, passkey, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  startServices();
  xTaskCreatePinnedToCore(worker, "ble-worker", 6144, nullptr, 1, nullptr, 0);
  startAdvertising();
}

// Only one security exchange runs at a time, so a device that connects while another is still
// securing its link is left unprotected and never listed. Ask again, a few times.
static void secureStragglers() {
  static uint32_t at = 0;
  static uint16_t handle[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
  static uint8_t asked[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
  if (millis() - at < 4000 || passkey) return;  // never over a code you are typing
  at = millis();
  std::vector<uint16_t> peers = server->getPeerDevices();
  for (size_t i = 0; i < peers.size() && i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) {
    uint16_t h = peers[i];
    if (server->getPeerInfoByHandle(h).isEncrypted()) continue;
    int slot = h % CONFIG_BT_NIMBLE_MAX_CONNECTIONS;
    if (handle[slot] != h) handle[slot] = h, asked[slot] = 0;
    if (asked[slot] >= 3) continue;
    if (NimBLEDevice::startSecurity(h)) asked[slot]++;  // busy is not an attempt
    return;  // one at a time
  }
}

// ---------------------------------------------------------------- loop
// What phones and computers show beside Owly's name in their battery and Bluetooth lists.
static void tellBattery() {
  static uint32_t looked = 0;
  static int told = -1;
  if (millis() - looked < 5000) return;
  looked = millis();
  int now = batteryPercent();
  if (!hid || now <= 0 || now == told) return;
  hid->setBatteryLevel(told = now, true);
}

void blePoll() {
  pollPairing(millis());
  tellBattery();
  stayVisible(millis());
  pollCards();
  static Event e;
  while (xQueueReceive(events, &e, 0) == pdTRUE) {
    switch (e.type) {
      case Ev::MediaOn:
        if (isBlocked(server->getPeerInfoByHandle(e.conn).getIdAddress())) break;
        if (Link* l = linkFor(e.conn, true)) l->media = true;
        listDevices();
        break;
      case Ev::Secured: {
        NimBLEAddress address = server->getPeerInfoByHandle(e.conn).getIdAddress();
        if (e.len && e.data[0]) unblock(address);  // pairing it again is asking for it back
        if (isBlocked(address)) {  // you disconnected it: turn it away, and say so
          turnedAway(address);
          server->disconnect(e.conn);
          break;
        }
        if (Link* l = linkFor(e.conn, true)) {
          l->address = address;
          l->tries = 0;
          l->probeAt = millis() + 800;
        }
        listDevices();
        fxConnect(true);
        break;
      }
      case Ev::Gone: {
        Link* l = linkFor(e.conn, false);
        bool known = l != nullptr;
        if (e.conn == phoneConn) {
          mediaForget(phoneConn);
          phoneConn = NO_CONN;
          st.call = Call();
          fetching = false;
          pendingCount = 0;
          for (int i = st.noteCount - 1; i >= 0; i--)  // its ids only last one connection
            if (st.notes[i].uid < LOCAL_IDS) removeNote(st.notes[i].uid);
          queue(Do::Drop);
        }
        if (l) *l = Link();
        if (known) fxConnect(false);
        tell.gone(e.conn);
        listDevices();
        break;
      }
      case Ev::Rx:
        if (Link* l = linkFor(e.conn, true)) {
          for (int i = 0; i < e.len; i++) {
            char c = (char)e.data[i];
            if (c == '\n') {
              tell.line(e.conn, l->rx);
              l->rx = "";
            } else if (l->rx.length() < 6000) {
              l->rx += c;
            }
          }
        }
        break;
      case Ev::AncsSource: onSourceEvent(e.data, e.len); break;
      case Ev::AncsData: onDataEvent(e.data, e.len); break;
      case Ev::Probed: onProbed(e.conn, e.data, e.len); break;
      case Ev::NowPlayingInfo: onNowPlaying(e.conn, e.data, e.len); break;
      case Ev::Commands: onCommands(e.conn, e.data, e.len); break;
      case Ev::PhoneTime:
        if (e.len >= 7 && !cfg.manualTime) setClock(e.data[0] | (e.data[1] << 8), e.data[2], e.data[3], e.data[4], e.data[5], e.data[6]);
        break;
    }
  }
  secureStragglers();
  findPhone();
  fetchNext();
}

// ---------------------------------------------------------------- commands
void bleSend(uint16_t conn, const String& line) {
  if (conn == 0xFFFE) {  // the USB cable (see console.cpp)
    Serial.println(line);
    return;
  }
  String out = line + "\n";
  uint16_t mtu = server->getPeerMTU(conn);
  size_t chunk = mtu > 3 ? mtu - 3 : 20;
  for (size_t i = 0; i < out.length(); i += chunk) {
    const uint8_t* piece = (const uint8_t*)out.c_str() + i;
    size_t n = min(chunk, (size_t)out.length() - i);
    // a long line can outrun the radio's buffers: wait for room, or it arrives with a hole
    for (int wait = 0; !tx->notify(piece, n, conn) && wait < 40; wait++) delay(5);
  }
}

void bleHello(uint16_t conn, const String& name, const String& os) {
  if (Link* l = linkFor(conn, false)) {
    l->name = name;
    l->os = os;
    l->bridge = true;
    listDevices();
  }
}

void bleActivity(uint16_t conn, uint32_t idleSeconds) {
  Link* l = linkFor(conn, false);
  if (!l) return;
  l->activeMs = (millis() - min<uint32_t>(idleSeconds, 86400) * 1000) | 1;
  if (idleSeconds >= 5 || st.target == conn) return;
  // Move to this computer once the chosen one has been left alone. A phone you chose stays chosen.
  if (playing) return;
  if (Link* chosen = linkFor(st.target, false)) {
    if (!chosen->bridge) return;
    if (chosen->activeMs && millis() - chosen->activeMs < 20000) return;
  }
  st.target = conn;
  st.dirty = true;
}

void bleMedia(uint16_t usage) {
  if (st.target == NO_CONN) return;
  uint16_t up = 0;
  mediaKeys->notify((const uint8_t*)&usage, 2, st.target);
  delay(8);
  mediaKeys->notify((const uint8_t*)&up, 2, st.target);
}

void blePlay(bool on) {
  playing = on;
  if (st.target == NO_CONN) return;
  // 11.25 to 15 ms while playing, then back to the everyday 15 to 30
  server->updateConnParams(st.target, on ? 9 : 12, on ? 12 : 24, 0, 500);
}

bool bleMouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) {
  uint8_t report[4] = {buttons, (uint8_t)x, (uint8_t)y, (uint8_t)wheel};
  return st.target == NO_CONN || mouseReport->notify(report, sizeof(report), st.target);
}

void blePad(const uint8_t* report, size_t size) {
  if (st.target != NO_CONN) padInput->notify(report, size, st.target);
}

void bleAction(const char* name) {
  if (st.target != NO_CONN) bleSend(st.target, String("{\"cmd\":\"action\",\"name\":\"") + name + "\"}");
}

// The iPhone's player takes "next repeat / shuffle setting" and, in apps that offer it, 15 s either way,
// but never a position. A computer's bridge is told where to go.
void bleMode(bool shuffle) {
  if (st.target == NO_CONN) return;
  if (st.target == phoneConn) {
    const uint8_t command = shuffle ? 8 : 7;  // AMS: advance shuffle, advance repeat
    queue(Do::Remote, phoneConn, &command, 1);
  } else {
    bleSend(st.target, String("{\"cmd\":\"mode\",\"what\":\"") + (shuffle ? "shuffle" : "repeat") + "\"}");
  }
}

void bleSeek(float seconds) {
  if (st.target == NO_CONN) return;
  if (st.target == phoneConn) {  // no position, but a jump where the app allows it
    const uint8_t command = seconds >= 0 ? 9 : 10;  // AMS: skip forward, skip backward
    queue(Do::Remote, phoneConn, &command, 1);
  } else {
    bleSend(st.target, String("{\"cmd\":\"seek\",\"to\":") + String(max(0.0f, seconds), 1) + "}");
  }
}

void bleText(const String& text) {
  if (st.target == NO_CONN) return;
  JsonDocument d;
  d["cmd"] = "text";
  d["text"] = text;
  String out;
  serializeJson(d, out);
  bleSend(st.target, out);
}

int bleBondCount() { return NimBLEDevice::getNumBonds(); }

void bleBonds(Print& out) {
  int n = NimBLEDevice::getNumBonds();
  out.printf("bonds: %d of %d\n", n, MYNEWT_VAL_BLE_STORE_MAX_BONDS);
  for (int i = 0; i < n; i++) out.printf("bond: %s\n", NimBLEDevice::getBondedAddress(i).toString().c_str());
}

void bleForgetAll() {
  for (uint16_t h : server->getPeerDevices()) server->disconnect(h);
  NimBLEDevice::deleteAllBonds();
}

void bleDisconnect(uint16_t conn, bool forget) {
  Link* l = linkFor(conn, false);
  if (!l) return;
  String name = "Device";
  for (auto& d : st.devices)
    if (d.used && d.conn == conn) name = d.name;
  if (!isBlocked(l->address)) blocked.push_back({l->address, name});
  if (forget) {
    NimBLEDevice::deleteBond(l->address);
    blocked.pop_back();  // forgotten devices can only return by pairing again
  }
  server->disconnect(conn);
  st.dirty = true;
}

void bleDisconnectAll() {
  for (auto& l : links)
    if (l.conn != NO_CONN) bleDisconnect(l.conn, false);
}

int bleAway() { return blocked.size(); }
String bleAwayName(int i) { return i >= 0 && i < (int)blocked.size() ? blocked[i].name : String(); }

void bleAllow(int i) {
  if (i < 0 || i >= (int)blocked.size()) return;
  blocked.erase(blocked.begin() + i);
  NimBLEDevice::startAdvertising();
  st.dirty = true;
}

void bleAcceptAll() {
  blocked.clear();
  if (radioOn) NimBLEDevice::startAdvertising();
}

bool bleOn() { return radioOn; }
void bleSetOn(bool on) {
  if (on == radioOn) return;
  radioOn = on;
  if (on) {
    blocked.clear();
    NimBLEDevice::startAdvertising();
  } else {
    NimBLEDevice::stopAdvertising();
    if (server)
      for (auto conn : server->getPeerDevices()) server->disconnect(conn);
  }
  st.dirty = true;
}

bool bleFull() { return server && server->getConnectedCount() >= CONFIG_BT_NIMBLE_MAX_CONNECTIONS; }

void bleRename(uint16_t conn, const String& name) {
  if (Link* l = linkFor(conn, false)) {
    storeSetDeviceName(l->address.toString().c_str(), plain(name, 18));
    listDevices();
  }
}

uint32_t blePasskey() { return passkey; }
int bleRssi(uint16_t conn) {
  int8_t rssi = 0;
  return ble_gap_conn_rssi(conn, &rssi) == 0 ? rssi : -100;
}

const char* bleName() {
  static char name[16];
  if (!name[0]) snprintf(name, sizeof(name), "%s %s", DEVICE_NAME, board::unitTag());
  return name;
}
