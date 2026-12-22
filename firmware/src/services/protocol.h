// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>

// Newline-delimited JSON from computers. Understands both Anthropic's Hardware Buddy
// messages (Claude desktop app) and the bridge's own messages (any other agent).
void protocolLine(uint16_t conn, const String& line);
void protocolDisconnected(uint16_t conn);
void protocolExpire();
void protocolDecide(bool allow);
void protocolChoose(int option);  // answer a question
void protocolLater();  // leave the question to the computer
