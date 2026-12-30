// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/place.h"
#include "core/text/plain_text.h"

#include <Preferences.h>
#include <string.h>

#include "core/state.h"

static Place place;
static Weather reading;
static uint32_t readAt = 0;

void weatherLoad() {
  Preferences p;
  p.begin("owly", true);
  Place saved;
  if (p.getBytesLength("place") == sizeof(saved)) p.getBytes("place", &saved, sizeof(saved));
  p.end();
  saved.name[sizeof(saved.name) - 1] = 0;
  if (saved.set && placeValid(saved.lat, saved.lon)) place = saved;
}

const Place& weatherPlace() { return place; }
const Weather& weatherNow() { return reading; }
uint32_t weatherAgeSeconds() { return reading.valid ? (millis() - readAt) / 1000 : 0xFFFFFFFF; }

static bool held = false;
void weatherHold() { held = true; }

static void keep() {
  if (held) return;
  Preferences p;
  p.begin("owly", false);
  p.putBytes("place", &place, sizeof(place));
  p.end();
}

bool weatherSetPlace(const char* name, float lat, float lon) {
  if (!placeValid(lat, lon)) return false;
  Place next;
  next.set = true;
  next.lat = lat, next.lon = lon;
  strlcpy(next.name, plain(name ? name : "", sizeof(next.name) - 1).c_str(), sizeof(next.name));
  bool moved = !place.set || fabsf(place.lat - lat) > 0.005f || fabsf(place.lon - lon) > 0.005f || strcmp(place.name, next.name);
  place = next;
  if (moved) {
    reading.valid = false;  // what was read is for somewhere else
    keep();
    st.dirty = true;
  }
  return true;
}

void weatherForget() {
  place = Place();
  reading = Weather();
  keep();
  st.dirty = true;
}

void weatherSet(const Weather& next) {
  reading = next;
  readAt = millis();
  st.dirty = true;
}
