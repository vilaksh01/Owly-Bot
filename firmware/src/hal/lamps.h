// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The wire to the side lights. A task of its own keeps them moving at an even pace while loop() builds a screen.
#pragma once
#include "core/look/lamp_light.h"

// `draw` says what they should show, 0..1; it is called from the task. False: nothing, and they fade out.
typedef bool (*LampDraw)(lamp::Lamp lamps[lamp::COUNT]);
void lampsBegin(LampDraw draw);
void lampsWake();  // there is something to show again
uint32_t lampsMicros();  // how long one drawing takes; there are 125 a second
bool lampsDark();  // they have faded out, and their power can go
