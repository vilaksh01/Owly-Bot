// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
struct esp_partition_t { char label[17]; };
inline const esp_partition_t* esp_ota_get_running_partition() { static const esp_partition_t p = {"emulator"}; return &p; }
