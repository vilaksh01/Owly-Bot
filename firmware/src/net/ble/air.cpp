// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What Owly says to everyone nearby: that it is here, that it can be paired, and its card for other Owlys.
#include <vector>

#include "net/ble.h"
#include "net/ble/inside.h"

namespace ble {
namespace {
NimBLEAdvertisementData usualAdvert, swiftAdvert;

void startAdvertising() {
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
void stayVisible(uint32_t now) {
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
const uint32_t SHOW_MS = 400, SHOW_EVERY = 2000, LISTEN_MS = 2500, LISTEN_EVERY = 15000;
struct Heard {
  uint8_t card[16];
  int8_t rssi;
};
QueueHandle_t heard = nullptr;
uint8_t myCard[16];
bool carded = false, showing = false, keen = false;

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

// While "Pair a device" is open, the advertisement alternates with the one Windows answers with
// an offer to pair. The bridge's service is in the other, so it is still found.
bool pairing = false, swiftShown = false;

void pollPairing(uint32_t now) {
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

void pollCards() {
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
}  // namespace

void airBegin() { startAdvertising(); }

void airPoll() {
  uint32_t now = millis();
  pollPairing(now);
  stayVisible(now);
  pollCards();
}
}  // namespace ble

using namespace ble;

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

void blePairing(bool on) { pairing = on; }
