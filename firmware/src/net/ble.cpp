// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// One Bluetooth LE peripheral that serves several links at once. This file has the links themselves and the messages with
// computers: JSON lines over a Nordic UART service, encrypted with a passkey because approvals travel this way.
// ble_phone.cpp is the iPhone, ble_keys.cpp the remote and the mouse, ble_air.cpp what everyone nearby can see.
#include "net/ble.h"

#include <ArduinoJson.h>

#include <vector>

#include "core/plain_text.h"
#include "core/state.h"
#include "core/store.h"
#include "core/theme.h"
#include "hal/board.h"
#include "hal/fx.h"
#include "net/ble_inside.h"

namespace ble {
Link links[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
NimBLEServer* server;
volatile bool radioOn = true;
volatile uint32_t passkey = 0;

namespace {
const char* const DEVICE_NAME = "Owly";
const char NUS_RX[] = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
const char NUS_TX[] = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

BleEvents tell;
NimBLECharacteristic* tx;

struct Event {
  Ev type;
  uint16_t conn;
  uint16_t len;
  uint8_t data[244];
};
QueueHandle_t events;

struct Away {
  NimBLEAddress address;
  String name;
};
std::vector<Away> blocked;  // disconnected by you; forgotten on restart

bool isBlocked(const NimBLEAddress& a) {
  for (auto& b : blocked)
    if (b.address == a) return true;
  return false;
}

void unblock(const NimBLEAddress& a) {
  for (size_t i = blocked.size(); i-- > 0;)
    if (blocked[i].address == a) blocked.erase(blocked.begin() + i);
}

// A device you disconnected is trying to come back. Without a word it just looks broken.
void turnedAway(const NimBLEAddress& a) {
  static uint32_t told = 0;
  if (told && millis() - told < 60000) return;  // it retries every few seconds
  told = millis() | 1;
  for (auto& b : blocked)
    if (b.address == a) toast("Bluetooth", b.name + " wants to reconnect. Tap to allow it.", SIGNAL);
  alert(Alert::Soft);
}
}  // namespace

void post(Ev type, uint16_t conn, const uint8_t* data, size_t len) {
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

void messageCame() { tell.message(); }

Link* linkFor(uint16_t conn, bool create) {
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
void listDevices() {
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

}  // namespace ble

using namespace ble;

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
}

void bleBegin(const BleEvents& to) {
  tell = to;
  events = xQueueCreate(48, sizeof(Event));
  NimBLEDevice::init(bleName());
  NimBLEDevice::setMTU(247);
  NimBLEDevice::setSecurityAuth(true, true, true);  // bond, passkey, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  startServices();
  keysBegin();
  workerBegin();
  airBegin();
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
void blePoll() {
  keysPoll();
  airPoll();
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
        if (e.conn == phoneConn) phoneGone();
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
      default: phoneEventCame(e.type, e.conn, e.data, e.len);
    }
  }
  secureStragglers();
  phonePoll();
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
