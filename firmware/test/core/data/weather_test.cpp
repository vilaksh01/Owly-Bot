// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/weather.h"

#include <string.h>

#include <string>

#include "test/check.h"

TEST(weatherWords) {
  CHECK(weatherSky(0) == Sky::Clear && weatherSky(2) == Sky::Partly && weatherSky(3) == Sky::Cloudy);
  CHECK(weatherSky(45) == Sky::Fog && weatherSky(53) == Sky::Drizzle && weatherSky(63) == Sky::Rain && weatherSky(81) == Sky::Rain);
  CHECK(weatherSky(73) == Sky::Snow && weatherSky(86) == Sky::Snow && weatherSky(96) == Sky::Storm && weatherSky(250) == Sky::Cloudy);
  CHECK(std::string(skyWords(Sky::Storm)) == "Storm" && std::string(skyWords(Sky::Partly)) == "Partly cloudy");
  CHECK(tempText(214, false) == "21\xC2\xB0" && tempText(-4, false) == "0\xC2\xB0" && tempText(-16, false) == "-2\xC2\xB0");
  CHECK(tempText(214, true) == "71\xC2\xB0" && tempText(0, true) == "32\xC2\xB0" && tempText(-400, true) == "-40\xC2\xB0");
  CHECK(placeValid(18.52f, 73.86f) && placeValid(-33.9f, 151.2f) && !placeValid(0, 0) && !placeValid(91, 10) && !placeValid(10, 181));
  CHECK(mapLink(18.5204f, 73.8567f) == "https://www.openstreetmap.org/?mlat=18.5204&mlon=73.8567#map=14/18.5204/73.8567");
  CHECK(weatherAge(10) == "Now" && weatherAge(300) == "5 min ago" && weatherAge(7200) == "2 h ago" && weatherAge(90000) == "Old");
}

TEST(everyCodeOfTheForecastHasASky) {
  struct {
    int first, last;
    Sky sky;
  } codes[] = {{0, 1, Sky::Clear},    {2, 2, Sky::Partly}, {3, 3, Sky::Cloudy}, {45, 45, Sky::Fog},  {48, 48, Sky::Fog},
               {51, 57, Sky::Drizzle}, {61, 67, Sky::Rain}, {71, 77, Sky::Snow},  {80, 82, Sky::Rain}, {85, 86, Sky::Snow},
               {95, 99, Sky::Storm}};
  for (int code = -1; code <= 101; code++) {
    Sky want = Sky::Cloudy;  // what an unknown code is
    for (auto& c : codes)
      if (code >= c.first && code <= c.last) want = c.sky;
    CHECK(weatherSky(code) == want);
  }
}

TEST(everySkyHasItsOwnWords) {
  const int SKIES = (int)Sky::Storm + 1;
  for (int a = 0; a < SKIES; a++)
    for (int b = 0; b < a; b++) CHECK(strcmp(skyWords((Sky)a), skyWords((Sky)b)));
}

TEST(aPlaceIsOnTheGlobe) {
  CHECK(placeValid(90, 180) && placeValid(-90, -180) && placeValid(0, 1) && placeValid(1, 0));
  CHECK(!placeValid(90.1f, 0) && !placeValid(-90.1f, 0) && !placeValid(1, 180.1f) && !placeValid(1, -180.1f));
  CHECK(!placeValid(0, 0));  // what a program that knows nothing says
}
