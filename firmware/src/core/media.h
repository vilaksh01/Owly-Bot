// SPDX-License-Identifier: Apache-2.0
// What is playing, from the iPhone (Apple Media Service) or a computer running the bridge.
#pragma once
#include <Arduino.h>

struct NowPlaying {
  uint16_t conn = 0xFFFF;
  bool playing = false;
  String title, artist, app;
  float duration = 0, elapsed = 0, rate = 1;  // seconds
  uint32_t atMs = 0;                          // when `elapsed` was true
  uint32_t changedMs = 0;
};
extern NowPlaying np;       // what the screens show
extern NowPlaying npPhone;  // the iPhone's player, which reports one fact at a time

// Offer one player's state for the screens. A player that only carries on does not push
// aside another that is playing; one that has just started does.
void mediaPublish(const NowPlaying& from, bool started);

bool mediaKnown();    // playing, or paused within the last ten minutes
bool mediaPlaying();
float mediaElapsed();
void mediaForget(uint16_t conn);
void mediaStarted();      // something began to play: the remote buttons go to that device
String mediaSource();     // the name of the device it is playing on
