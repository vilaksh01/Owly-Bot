// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Text from a phone, a computer or a web page, made fit for the screen.
#pragma once
#include <Arduino.h>

void plainBegin(bool (*drawable)(uint32_t codepoint));  // which characters beyond ASCII the screen can show
String plain(const String& in, size_t maxLen);
// A computer or phone as the screen calls it: "Sam's MacBook Pro" is "MacBook Pro".
String deviceName(const String& in);
