// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/weather.h"

#include <math.h>
#include <stdio.h>

Sky weatherSky(int code) {
  if (code == 0 || code == 1) return Sky::Clear;
  if (code == 2) return Sky::Partly;
  if (code == 3) return Sky::Cloudy;
  if (code == 45 || code == 48) return Sky::Fog;
  if (code >= 51 && code <= 57) return Sky::Drizzle;
  if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return Sky::Rain;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return Sky::Snow;
  if (code >= 95 && code <= 99) return Sky::Storm;
  return Sky::Cloudy;  // a code this does not know is cloud, rather than nothing
}

const char* skyWords(Sky sky) {
  switch (sky) {
    case Sky::Clear: return "Clear sky";  // not "Clear", which the screens already use for erasing
    case Sky::Partly: return "Partly cloudy";
    case Sky::Cloudy: return "Cloudy";
    case Sky::Fog: return "Fog";
    case Sky::Drizzle: return "Drizzle";
    case Sky::Rain: return "Rain";
    case Sky::Snow: return "Snow";
    case Sky::Storm: return "Storm";
  }
  return "Cloudy";
}

std::string tempText(int tenths, bool fahrenheit) {
  float c = tenths / 10.0f;
  int whole = (int)lroundf(fahrenheit ? c * 9.0f / 5.0f + 32.0f : c);
  if (whole == 0) whole = 0;  // never "-0"
  return std::to_string(whole) + "\xC2\xB0";
}

bool placeValid(float lat, float lon) {
  return lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180 && !(lat == 0 && lon == 0);
}

std::string mapLink(float lat, float lon) {
  char text[120];
  snprintf(text, sizeof(text), "https://www.openstreetmap.org/?mlat=%.4f&mlon=%.4f#map=14/%.4f/%.4f", lat, lon, lat, lon);
  return text;
}

std::string weatherAge(uint32_t seconds) {
  if (seconds < 90) return "Now";
  if (seconds < 90 * 60) return std::to_string((seconds + 30) / 60) + " min ago";
  if (seconds < 24 * 3600) return std::to_string((seconds + 1800) / 3600) + " h ago";
  return "Old";
}
