// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The living owl: it senses (motion, heat, the hour, your agents) and keeps one mood, which
// Home and the screensaver both show. What it learns about your day stays on the device.
#pragma once
#include "core/owl/owl_mind.h"

void owlPoll();     // call from loop() while the screen is on
void owlTouched();  // you used Owly just now
void owlRelieved();  // your computer has finished a long piece of work
Mood owlMood();
int owlDays();  // days it has been used on, as it has learned them
uint32_t owlMoodAt();                    // when the mood began, for animating it
void owlForce(Mood mood, uint32_t ms);   // for tests
void owlFeel(Moved moved);               // the same as moving it, for tests
const char* owlPosture();                // "flat", "upright", "upside down"...: how it is being kept
void owlTilt(float& x, float& y);        // -1..1: where "down" pulls its eyes
