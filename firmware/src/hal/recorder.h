// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Voice notes on the SD card (16 kHz mono WAV in /owly/notes), and playing them back.
// A separate task keeps the microphone fed, so drawing the screen never causes gaps;
// writing to the card happens in loop(), because the card shares its wires with the display.
#pragma once
#include <Arduino.h>

void recorderPoll();  // call from loop()

bool recStart();  // false: see recError()
void recStop();
void recTogglePause();
bool recActive();
bool recPaused();
uint32_t recMillis();  // length recorded so far
uint8_t recLevel();    // 0..255, for the meter
const char* recError();

bool playStart(const String& path);
void playStop();
void playTogglePause();
bool playActive();  // loaded, playing or paused
bool playPaused();
float playProgress();  // 0..1
uint32_t playTotalMillis();

uint32_t wavMillis(uint32_t fileSize);  // length of one of our notes
