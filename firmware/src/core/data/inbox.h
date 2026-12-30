// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The list of messages in `st`, newest first.
#pragma once
#include <Arduino.h>

void addMessage(uint32_t uid, const String& app, const String& title, const String& body, uint32_t color,
                const String& at = "");  // at the top, in place of an older one with this uid
void addEvent(const String& who, const String& title, const String& body, uint32_t color);  // something of Owly's own
void removeMessage(uint32_t uid);
