// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>
struct WiFiClient : public Stream { bool connected() { return false; } };
struct WiFiClientSecure : public WiFiClient { void setInsecure() {} void setCACertBundle(const uint8_t*) {} };
