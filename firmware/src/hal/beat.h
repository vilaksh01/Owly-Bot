// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The microphone, used only to feel the beat of music playing in the room. Only a level is kept:
// the samples are dropped as soon as they have been looked at (see core/music/beat.h).
#pragma once
#include <Arduino.h>

// Call from loop(). Listens while `wanted`; stops at once when it is not.
void beatPoll(bool wanted);
// The speaker or the recorder is about to use the shared audio wires: let go of the microphone.
void beatYield();
bool beatListening();
// 1 as a beat lands, falling away; keeps time through a missed beat. Below 0 when nothing is heard.
// `late` asks for the pulse that many milliseconds after the beat, so it can climb a row of lights.
float beatPulse(uint32_t now, uint32_t late = 0);
// What the room sounds like, each 0 to 1 against its own loudest lately; all 0 when nothing is heard.
void beatBands(float& bass, float& treble, float& loud);
void beatReport(Print& out);  // for the `beat` test command over USB
bool micAnswers();            // starts and stops it, for the same tests
