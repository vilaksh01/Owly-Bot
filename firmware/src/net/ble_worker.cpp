// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The Bluetooth calls that wait for the other end, in a task of their own. It alone uses the phone's characteristics.
#include "net/ble_inside.h"

namespace ble {
namespace {
static const char AMS_SERVICE[] = "89D3502B-0F36-433A-8EF4-C502AD55F8DC";
static const char AMS_UPDATE[] = "2F7CABCE-808D-411F-9A0C-BB92BA96C102";
static const char AMS_REMOTE[] = "9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2";
static const char ANCS_SOURCE[] = "9FBF120D-6301-42D9-8C58-25E699A21DBD";
static const char ANCS_CONTROL[] = "69D1D8F3-45E1-49A8-9821-9BBDFDAAD9D9";
static const char ANCS_DATA[] = "22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB";

struct Job {
  Do what;
  uint16_t conn;
  uint8_t len;
  uint8_t data[JOB_BYTES];
};
QueueHandle_t jobs;

volatile uint16_t ancsConn = NO_CONN;           // used by the notify callbacks
NimBLERemoteCharacteristic* control = nullptr;
NimBLERemoteCharacteristic* amsRemote = nullptr;  // the phone's player, to be told what to do

void probe(uint16_t conn) {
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

void worker(void*) {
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
}  // namespace

void workerBegin() {
  jobs = xQueueCreate(48, sizeof(Job));
  xTaskCreatePinnedToCore(worker, "ble-worker", 6144, nullptr, 1, nullptr, 0);
}

void queue(Do what, uint16_t conn, const uint8_t* data, size_t len) {
  Job j = {what, conn, (uint8_t)min(len, sizeof(j.data)), {}};
  if (j.len) memcpy(j.data, data, j.len);
  xQueueSend(jobs, &j, 0);
}
}  // namespace ble
