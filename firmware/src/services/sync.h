// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Keeping the to-do list and the notes in step with a folder on a computer. The computer asks
// and decides; Owly only reports what it has and writes what it is told.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

bool syncLine(uint16_t conn, const String& cmd, JsonDocument& d);  // false: not a sync message
void syncPoll();  // call from loop(): tells computers that something changed here
