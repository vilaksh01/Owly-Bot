// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Where Owly is and what the weather there is: what to keep, how to word it, and the link to a map.
// No hardware here. The computer's bridge or the web page does the looking up; Owly has no GPS.
#pragma once
#include <stdint.h>
#include <string>

struct Place {
  bool set = false;
  float lat = 0, lon = 0;
  char name[24] = "";
};

struct Weather {
  bool valid = false;
  int16_t tenths = 0;  // now, in tenths of a degree Celsius
  uint8_t code = 0;    // the WMO weather code that Open-Meteo reports
  bool day = true;
  int8_t high = 0, low = 0;  // today, whole degrees Celsius
  uint8_t rain = 0;          // chance of rain today, percent
  uint8_t wind = 0;          // km/h
};

enum class Sky : uint8_t { Clear, Partly, Cloudy, Fog, Drizzle, Rain, Snow, Storm };

Sky weatherSky(int code);
const char* skyWords(Sky sky);  // in English; the screen translates it
// "21°" or "70°". Celsius is kept as tenths, so rounding happens once and the same way everywhere.
std::string tempText(int tenthsCelsius, bool fahrenheit);
// Whether a place is real: latitude and longitude in range and not both zero (a missing field reads as 0).
bool placeValid(float lat, float lon);
// A map in any browser or maps app, to scan from the screen.
std::string mapLink(float lat, float lon);
// How old a reading is, in the fewest words: "Now", "5 min ago", "2 h ago", "Old" after a day.
std::string weatherAge(uint32_t seconds);
