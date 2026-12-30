// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/power.h"

#include <M5Unified.h>
#include <Preferences.h>

#include "hal/gauge.h"

static Gauge gauge;
static bool plugged = false;
static int saved = -1, warning = -1;

// What the battery really gives out with the screen dark [0] and lit [1], kept when the cable
// comes back so it can be read over USB.
struct Drain {
  float ma[2];
  uint32_t samples[2];  // two a second
};
static Drain drain = {};

static void keepDrain() {
  if (drain.samples[0] + drain.samples[1] < 120) return;  // under a minute says nothing
  Preferences p;
  p.begin("owlypow", false);
  p.putBytes("drain", &drain, sizeof(drain));
  p.end();
  drain = {};
}

int batteryPercent() { return gauge.shown < 0 ? 0 : gauge.shown; }
bool cableIn() { return plugged; }
bool charging() { return M5.Power.isCharging() == m5::Power_Class::is_charging; }
int batteryMillivolts() { return M5.Power.getBatteryVoltage(); }
int batteryMilliamps() { return M5.Power.getBatteryCurrent(); }

void powerRemember() {
  if (gauge.shown < 0 || gauge.shown == saved) return;
  Preferences p;
  p.begin("owlypow", false);
  p.putInt("pct", saved = gauge.shown);
  p.end();
}

// The current check keeps the 5 V output for the lights from looking like a charger.
static bool cableNow(float ma) {
  return charging() || (M5.Power.getVBUSVoltage() > 4500 && ma > -20);
}

static void sample() {
  float mv = M5.Power.getBatteryVoltage(), ma = M5.Power.getBatteryCurrent();
  if (mv < 2500) return;  // a failed read, not an empty battery
  gauge.update(mv, ma, plugged, millis(), saved);
}

void powerBegin() {
  Preferences p;
  p.begin("owlypow", true);
  saved = p.isKey("pct") ? p.getInt("pct", -1) : -1;
  p.end();
  plugged = cableNow(M5.Power.getBatteryCurrent());
  sample();
}

bool powerPoll(bool screenLit) {
  static uint32_t last = 0;
  static int disagree = 0;
  if (millis() - last < 500) return false;
  last = millis();
  bool arrived = false;
  float ma = M5.Power.getBatteryCurrent();
  if (!plugged && ma < 0) {
    drain.ma[screenLit] -= ma;
    drain.samples[screenLit]++;
  }
  if (cableNow(ma) != plugged) {
    if (++disagree >= 3) {  // a second and a half: one odd reading is not a cable
      plugged = !plugged;
      arrived = plugged;
      disagree = 0;
      if (arrived) keepDrain();
    }
  } else {
    disagree = 0;
  }
  sample();
  if (abs(gauge.shown - saved) >= 2) powerRemember();
  return arrived;
}

int powerWarning() {
  int level = batteryPercent();
  if (plugged || level > 25) {
    warning = -1;
    return -1;
  }
  int now = level <= 1 && gauge.rest < 3350 ? 0 : level <= 10 ? 10 : level <= 20 ? 20 : -1;
  if (now < 0 || (warning >= 0 && now >= warning)) return -1;
  return warning = now;
}

void powerRaw(Stream& out) {
  out.printf("vbus=%d mV bat=%d%% %d mV current=%d mA charging=%d\n", M5.Power.getVBUSVoltage(),
             (int)M5.Power.getBatteryLevel(), M5.Power.getBatteryVoltage(), (int)M5.Power.getBatteryCurrent(),
             (int)M5.Power.isCharging());
}

void powerReport(Stream& out) {
  out.printf("power: shown=%d%% rest=%d mV now=%d mV %d mA cable=%d vbus=%d mV\n", batteryPercent(), (int)gauge.rest,
             (int)M5.Power.getBatteryVoltage(), (int)M5.Power.getBatteryCurrent(), (int)plugged,
             (int)M5.Power.getVBUSVoltage());
  Drain d = {};
  Preferences p;
  p.begin("owlypow", true);
  if (p.getBytesLength("drain") == sizeof(d)) p.getBytes("drain", &d, sizeof(d));
  p.end();
  for (int lit = 1; lit >= 0; lit--)
    if (d.samples[lit])
      out.printf("power: last on battery, screen %s: %d mA over %u s\n", lit ? "lit" : "dark",
                 (int)(d.ma[lit] / d.samples[lit]), (unsigned)(d.samples[lit] / 2));
}
