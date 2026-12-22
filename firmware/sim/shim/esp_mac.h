// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>
#define ESP_MAC_BT 2
inline int esp_read_mac(uint8_t* m, int) { memset(m, 0, 6); return 0; }
